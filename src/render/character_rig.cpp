#include "render/character_rig.h"

#include "ecs/components/animator.h"
#include "ecs/components/hierarchy.h"
#include "ecs/components/mesh.h"
#include "ecs/components/name.h"
#include "ecs/components/opaque_material.h"
#include "ecs/core/scene.h"
#include "ecs/core/scene_view.h"
#include "game/math_util.h"
#include "math/evogine_math.h"
#include "resource/asset_manager.h"
#include "resource/material.h"
#include "resource/mesh.h"
#include "resource/texture.h"
#include "utils/logger.h"

#include "compiled/warning_off.h"
#include <algorithm>
#include <cstring>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
// A rotation, as the images of the x, y and z axes.
struct Basis
{
    FVec3 x{1.0f, 0.0f, 0.0f};
    FVec3 y{0.0f, 1.0f, 0.0f};
    FVec3 z{0.0f, 0.0f, 1.0f};

    [[nodiscard]]
    FVec3 operator*(const FVec3 &v) const
    {
        return x * v.x + y * v.y + z * v.z;
    }
    [[nodiscard]]
    Basis operator*(const Basis &other) const
    {
        return Basis{*this * other.x, *this * other.y, *this * other.z};
    }
};

// A frame whose y axis is `up` and whose x axis is as close to `right` as it can be.
Basis Frame(const FVec3 &right, const FVec3 &up)
{
    const FVec3 y = math::GetNormalized(up);
    FVec3 x = right - y * math::GetDotProduct(right, y);
    x = math::GetLength(x) > 1e-4f ? math::GetNormalized(x) : FVec3{1.0f, 0.0f, 0.0f};
    return Basis{x, y, math::GetCrossProduct(x, y)};
}

// The shortest rotation that turns direction `from` onto `to`.
Basis Arc(const FVec3 &from, const FVec3 &to)
{
    const FVec3 a = math::GetNormalized(from);
    const Float to_length = math::GetLength(to);
    if (to_length < 1e-4f)
    {
        return Basis{};
    }
    const FVec3 b = to * (1.0f / to_length);
    const Float c = math::GetDotProduct(a, b);
    FVec3 v = math::GetCrossProduct(a, b);
    if (c < -0.9999f)
    {
        // Opposite: half a turn about any axis square to `a`.
        FVec3 axis = math::GetCrossProduct(a, FVec3{1.0f, 0.0f, 0.0f});
        if (math::GetLength(axis) < 0.1f)
        {
            axis = math::GetCrossProduct(a, FVec3{0.0f, 1.0f, 0.0f});
        }
        axis = math::GetNormalized(axis);
        const auto turn = [&](const FVec3 &p) { return axis * (2.0f * math::GetDotProduct(axis, p)) - p; };
        return Basis{turn({1, 0, 0}), turn({0, 1, 0}), turn({0, 0, 1})};
    }
    const Float k = 1.0f / (1.0f + c);
    const auto rotate = [&](const FVec3 &p)
    { return p + math::GetCrossProduct(v, p) + math::GetCrossProduct(v, math::GetCrossProduct(v, p)) * k; };
    return Basis{rotate({1, 0, 0}), rotate({0, 1, 0}), rotate({0, 0, 1})};
}

Mat4 Affine(const Basis &basis, const FVec3 &translation)
{
    Mat4 m = Mat4::GetIdentity();
    m[0] = FVec4(basis.x, 0.0f);
    m[1] = FVec4(basis.y, 0.0f);
    m[2] = FVec4(basis.z, 0.0f);
    m[3] = FVec4(translation, 1.0f);
    return m;
}

constexpr const Char *CENTER_NAMES[] = {"Hips", "Spine", "Chest", "Neck", "Head"};
constexpr const Char *SIDE_NAMES[] = {"Shoulder", "UpperArm", "LowerArm", "Hand",
                                      "UpperLeg", "LowerLeg", "Foot",     "Toes"};
// The same side joints as other exporters name them (Mixamo and Unity humanoids, which the
// Kenney characters use): Left/Right + this.
constexpr const Char *SIDE_ALIASES[] = {"Shoulder", "Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot", "ToeBase"};
enum SidePart : int
{
    SHOULDER,
    UPPER_ARM,
    LOWER_ARM,
    HAND,
    UPPER_LEG,
    LOWER_LEG,
    FOOT,
    TOES
};

int SideJoint(const int side, const int part)
{
    return CharacterRig::SIDE_JOINTS + side * 8 + part;
}
} // namespace

Bool CharacterRig::Load(const std::string &path, const Float height)
{
    scene = resource::AssetManager::GetInstance()->Load<ecs::Scene>(resource::AssetPath{path.c_str()});
    if (!scene.isValid() || scene.get() == nullptr)
    {
        LOGERROR("Could not load character model %s", path.c_str());
        return false;
    }
    ecs::Scene &model = *scene.get();

    // The skin: its joints (by name) and their inverse bind matrices.
    const ecs::components::Animator *animator = nullptr;
    for (const ecs::EntityID entity : ecs::SceneView<ecs::components::Animator>(model))
    {
        animator = model.Get<ecs::components::Animator>(entity);
        break;
    }
    resource::Mesh *found_mesh = nullptr;
    for (const ecs::EntityID entity : ecs::SceneView<ecs::components::Mesh>(model))
    {
        const auto *component = model.Get<ecs::components::Mesh>(entity);
        if (!component->mesh.isValid())
        {
            continue;
        }
        found_mesh = component->mesh.get();
        if (const auto *material = model.Get<ecs::components::OpaqueMaterial>(entity);
            material != nullptr && material->material.isValid())
        {
            const auto &textures = material->material->GetMaterialData().textureParameters;
            if (const auto it = textures.find("baseColorTexture"); it != textures.end())
            {
                texture = it->second;
            }
        }
        break;
    }
    if (animator == nullptr || found_mesh == nullptr || !texture.isValid())
    {
        LOGERROR("%s needs one skinned, textured mesh", path.c_str());
        return false;
    }

    const size_t count = animator->jointInfos.size();
    std::vector<FVec3> bind_positions(count);
    std::vector<std::string> names(count);
    for (size_t i = 0; i < count; ++i)
    {
        const auto &[entity, inverse_bind] = animator->jointInfos[i];
        const Mat4 bind = math::GetInversed(inverse_bind);
        bind_positions[i] = FVec3{bind[3].x, bind[3].y, bind[3].z};
        if (const auto *name = model.Get<ecs::components::Name>(entity))
        {
            names[i] = name->name;
        }
    }
    const auto find = [&](const std::string &name)
    {
        for (size_t i = 0; i < count; ++i)
        {
            if (names[i] == name)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    for (int j = 0; j < SIDE_JOINTS; ++j)
    {
        joints[static_cast<size_t>(j)].skinIndex = find(CENTER_NAMES[j]);
    }
    if (joints[CHEST].skinIndex < 0)
    {
        joints[CHEST].skinIndex = find("Spine1");
    }
    for (int side = 0; side < 2; ++side)
    {
        const std::string prefix = side == 0 ? "Right" : "Left";
        for (int part = 0; part < 8; ++part)
        {
            int index = find(prefix + SIDE_NAMES[part]);
            if (index < 0)
            {
                index = find(prefix + SIDE_ALIASES[part]);
            }
            if (index < 0 && part == TOES)
            {
                index = find(prefix + "Toes");
            }
            joints[static_cast<size_t>(SideJoint(side, part))].skinIndex = index;
        }
    }
    // Shoulders and toes are optional: without one, the arm hangs straight off the chest (or the
    // foot has no toes), and the stand-in shares its parent's skin joint.
    for (int side = 0; side < 2; ++side)
    {
        JointInfo &shoulder = joints[static_cast<size_t>(SideJoint(side, SHOULDER))];
        if (shoulder.skinIndex < 0)
        {
            shoulder.skinIndex = joints[CHEST].skinIndex;
            optional[static_cast<size_t>(SideJoint(side, SHOULDER))] = true;
        }
        JointInfo &toes = joints[static_cast<size_t>(SideJoint(side, TOES))];
        if (toes.skinIndex < 0)
        {
            toes.skinIndex = joints[static_cast<size_t>(SideJoint(side, FOOT))].skinIndex;
            optional[static_cast<size_t>(SideJoint(side, TOES))] = true;
        }
    }
    for (int j = 0; j < JOINT_COUNT; ++j)
    {
        if (joints[static_cast<size_t>(j)].skinIndex < 0)
        {
            LOGERROR("%s has no joint for part %d of the humanoid skeleton", path.c_str(), j);
            return false;
        }
    }

    // Skin joints the humanoid doesn't drive (fingers, an upper chest, IK helpers) move with the
    // nearest joint above them that it does.
    std::vector<int> driven(count, -1);
    for (int j = 0; j < JOINT_COUNT; ++j)
    {
        if (!optional[static_cast<size_t>(j)])
        {
            driven[static_cast<size_t>(joints[static_cast<size_t>(j)].skinIndex)] = j;
        }
    }
    followers.assign(count, HIPS);
    for (size_t i = 0; i < count; ++i)
    {
        ecs::EntityID entity = animator->jointInfos[i].first;
        for (int depth = 0; depth < 64; ++depth)
        {
            const auto at = std::find_if(animator->jointInfos.begin(), animator->jointInfos.end(),
                                         [&](const auto &info) { return info.first == entity; });
            if (at != animator->jointInfos.end())
            {
                const auto skin = static_cast<size_t>(at - animator->jointInfos.begin());
                if (driven[skin] >= 0)
                {
                    followers[i] = driven[skin];
                    break;
                }
            }
            const auto *hierarchy = model.Get<ecs::components::Hierarchy>(entity);
            if (hierarchy == nullptr || hierarchy->parent == entity || hierarchy->parent == 0)
            {
                break;
            }
            entity = hierarchy->parent;
        }
    }
    joints[SPINE].parent = HIPS;
    joints[CHEST].parent = SPINE;
    joints[NECK].parent = CHEST;
    joints[HEAD].parent = NECK;
    for (int side = 0; side < 2; ++side)
    {
        joints[static_cast<size_t>(SideJoint(side, SHOULDER))].parent = CHEST;
        joints[static_cast<size_t>(SideJoint(side, UPPER_LEG))].parent = HIPS;
        for (const int part : {UPPER_ARM, LOWER_ARM, HAND, LOWER_LEG, FOOT, TOES})
        {
            joints[static_cast<size_t>(SideJoint(side, part))].parent = SideJoint(side, part - 1);
        }
    }

    // glTF models face +z with their left hand at +x; in pose space x is the right, so the model
    // is mirrored across x (which also makes its handedness match the game's).
    const Float model_height = found_mesh->localBounds.max.y;
    const Float scale = model_height > 0.05f ? height / model_height : 1.0f;
    Mat4 mirror = Mat4::GetIdentity();
    mirror[0] = FVec4(-scale, 0.0f, 0.0f, 0.0f);
    mirror[1] = FVec4(0.0f, scale, 0.0f, 0.0f);
    mirror[2] = FVec4(0.0f, 0.0f, scale, 0.0f);
    for (JointInfo &joint : joints)
    {
        const FVec3 &p = bind_positions[static_cast<size_t>(joint.skinIndex)];
        joint.bind = FVec3{-p.x * scale, p.y * scale, p.z * scale};
    }
    toBindSpace.assign(count, Mat4::GetIdentity());
    for (size_t i = 0; i < count; ++i)
    {
        toBindSpace[i] = mirror * animator->jointInfos[i].second;
    }
    headSize = std::max(0.1f, found_mesh->localBounds.max.y * scale - joints[HEAD].bind.y);
    mesh = found_mesh;
    LOGINFO("Loaded character %s: %d joints, %.2f tall", path.c_str(), static_cast<int>(count),
            static_cast<double>(found_mesh->localBounds.max.y * scale));
    return true;
}

void CharacterRig::Pose(const PlayerPose &pose, const FVec3 &base, const Float yaw, std::vector<Mat4> &bones,
                        FVec3 &head_center, FVec3 &head_forward) const
{
    std::array<Basis, JOINT_COUNT> rotation{};
    std::array<FVec3, JOINT_COUNT> position{};
    // A limb bone stretches (or squashes) along its length to reach its target, so models whose
    // proportions differ from the pose's (short legs, long arms) still plant their feet and hold
    // the gun. `bone` is the joint's rotation with that stretch, used to place it and its mesh.
    std::array<Basis, JOINT_COUNT> bone{};
    const auto offset = [&](const int j)
    {
        const JointInfo &joint = joints[static_cast<size_t>(j)];
        return joint.bind - joints[static_cast<size_t>(joint.parent)].bind;
    };
    // Each joint after the hips hangs off its parent: turn the bind offset by the parent.
    const auto place = [&](const int j)
    {
        const auto parent = static_cast<size_t>(joints[static_cast<size_t>(j)].parent);
        position[static_cast<size_t>(j)] = position[parent] + bone[parent] * offset(j);
        bone[static_cast<size_t>(j)] = rotation[static_cast<size_t>(j)];
    };
    // A limb joint turned (as little as it can from its parent's turn) to point at `target`, a
    // point in pose space, and stretched to reach it.
    const auto aim = [&](const int j, const int child, const FVec3 &target)
    {
        const auto index = static_cast<size_t>(j);
        const Basis &parent = rotation[static_cast<size_t>(joints[index].parent)];
        const FVec3 reach = target - position[index];
        rotation[index] = Arc(parent * offset(child), reach) * parent;
        const Float length = math::GetLength(offset(child));
        const Float stretch =
            length > 1e-4f ? math::Clamp(math::GetLength(reach) / length, 0.5f, 2.0f) : 1.0f;
        const FVec3 along = math::GetLength(reach) > 1e-4f ? math::GetNormalized(reach) : FVec3{0.0f, -1.0f, 0.0f};
        const auto pull = [&](const FVec3 &v) { return v + along * (math::GetDotProduct(along, v) * (stretch - 1.0f)); };
        const Basis &turned = rotation[index];
        bone[index] = Basis{pull(turned.x), pull(turned.y), pull(turned.z)};
    };

    const Basis hips = Frame(pose.hip[0] - pose.hip[1], {0.0f, 1.0f, 0.0f});
    const Basis torso = Frame(pose.shoulder[0] - pose.shoulder[1], pose.neck - pose.pelvis);
    rotation[HIPS] = hips;
    bone[HIPS] = hips;
    position[HIPS] = pose.pelvis;
    rotation[SPINE] = torso;
    place(SPINE);
    rotation[CHEST] = torso;
    place(CHEST);
    rotation[NECK] = torso;
    place(NECK);
    // The head nods, tilts and turns on top of the torso, as on the trooper.
    const FVec3 head_up = math::GetNormalized(torso.y * std::cos(pose.headNod) - torso.z * std::sin(pose.headNod) +
                                              torso.x * std::sin(pose.headTilt));
    const FVec3 head_right = torso.x * std::cos(pose.headTurn) - torso.z * std::sin(pose.headTurn);
    rotation[HEAD] = Frame(head_right, head_up);
    place(HEAD);

    for (int side = 0; side < 2; ++side)
    {
        const auto at = [&](const int part) { return SideJoint(side, part); };
        rotation[static_cast<size_t>(at(SHOULDER))] = torso;
        place(at(SHOULDER));
        place(at(UPPER_ARM));
        aim(at(UPPER_ARM), at(LOWER_ARM), pose.elbow[side]);
        place(at(LOWER_ARM));
        aim(at(LOWER_ARM), at(HAND), pose.hand[side]);
        rotation[static_cast<size_t>(at(HAND))] = rotation[static_cast<size_t>(at(LOWER_ARM))];
        place(at(HAND));

        place(at(UPPER_LEG));
        aim(at(UPPER_LEG), at(LOWER_LEG), pose.knee[side]);
        place(at(LOWER_LEG));
        aim(at(LOWER_LEG), at(FOOT), pose.foot[side]);
        // Feet stay flat, pointing the way the hips do.
        rotation[static_cast<size_t>(at(FOOT))] = hips;
        place(at(FOOT));
        rotation[static_cast<size_t>(at(TOES))] = hips;
        place(at(TOES));
    }

    // Limbs cut off by the lightsaber: everything from the upper arm (or leg) down shrinks to
    // nothing at the shoulder (or hip), leaving a stump.
    for (int side = 0; side < 2; ++side)
    {
        for (int limb = 0; limb < 2; ++limb)
        {
            const int bit = limb == 0 ? side : 2 + side;
            if ((pose.severed & (1U << bit)) == 0)
            {
                continue;
            }
            const int first = limb == 0 ? UPPER_ARM : UPPER_LEG;
            const int last = limb == 0 ? HAND : TOES;
            const FVec3 root = position[static_cast<size_t>(SideJoint(side, first))];
            for (int part = first; part <= last; ++part)
            {
                const auto j = static_cast<size_t>(SideJoint(side, part));
                constexpr Float GONE = 0.001f;
                bone[j] = Basis{bone[j].x * GONE, bone[j].y * GONE, bone[j].z * GONE};
                position[j] = root;
            }
        }
    }

    // Pose space to the world (relative to `base`): PoseToWorld is affine, so take its axes.
    const FVec3 origin = PoseToWorld(pose, base, yaw, {0.0f, 0.0f, 0.0f});
    const Basis world{PoseToWorld(pose, base, yaw, {1.0f, 0.0f, 0.0f}) - origin,
                      PoseToWorld(pose, base, yaw, {0.0f, 1.0f, 0.0f}) - origin,
                      PoseToWorld(pose, base, yaw, {0.0f, 0.0f, 1.0f}) - origin};
    const Mat4 to_world = Affine(world, origin - base);

    bones.assign(toBindSpace.size(), to_world);
    // Every skin joint moves rigidly with the humanoid joint that drives it (itself, or the
    // nearest one above it).
    for (size_t i = 0; i < bones.size(); ++i)
    {
        const auto j = static_cast<size_t>(followers[i]);
        const auto driver = static_cast<size_t>(joints[j].skinIndex);
        bones[i] = to_world * Affine(bone[j], position[j]) * toBindSpace[driver];
    }
    head_center = PoseToWorld(pose, base, yaw, position[HEAD] + rotation[HEAD].y * (headSize * 0.45f));
    head_forward = math::GetNormalized(world * rotation[HEAD].z);
}
} // namespace evo
