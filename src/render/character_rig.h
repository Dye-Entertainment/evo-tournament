#pragma once
#include "game/player_pose.h"
#include "primitive/mat4.h"
#include "resource/asset_proxy.h"

#include "compiled/warning_off.h"
#include <array>
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace ecs
{
class Scene;
}
namespace resource
{
class Mesh;
class Texture;
} // namespace resource

namespace evo
{
// A skinned humanoid loaded from a .glb (read by the engine's glTF reader) and posed by the
// game's PlayerPose instead of animation clips. It expects the joint names the character
// designer exports: Hips, Spine, Chest, Neck, Head, and Left/Right Shoulder, UpperArm, LowerArm,
// Hand, UpperLeg, LowerLeg, Foot and Toes; or the Mixamo/Unity humanoid names (Left/Right Arm,
// ForeArm, UpLeg, Leg...). Other joints (fingers, helpers) follow the nearest one above them.
class CharacterRig
{
  public:
    enum Joint : UInt8
    {
        HIPS,
        SPINE,
        CHEST,
        NECK,
        HEAD,
        // Then per side, right side first (pose side 0): shoulder, upper arm, lower arm, hand,
        // upper leg, lower leg, foot, toes.
        SIDE_JOINTS,
        JOINT_COUNT = SIDE_JOINTS + 16
    };

    // Loads the model; `height` is how tall it should stand, in pose units. Its limbs stretch
    // to fit the pose whatever its proportions.
    Bool Load(const std::string &path, Float height);
    [[nodiscard]]
    Bool IsLoaded() const
    {
        return mesh != nullptr;
    }
    [[nodiscard]]
    resource::Mesh *GetMesh() const
    {
        return mesh;
    }
    [[nodiscard]]
    const resource::AssetProxy<resource::Texture> &GetTexture() const
    {
        return texture;
    }

    // The bone matrices (in the skin's joint order) for `pose`, for a player standing at `base`
    // facing `yaw`; they place the mesh relative to `base`. `head_center`/`head_forward` are set
    // to where the head ended up, in the world.
    void Pose(const PlayerPose &pose, const FVec3 &base, Float yaw, std::vector<Mat4> &bones, FVec3 &head_center,
              FVec3 &head_forward) const;

  private:
    struct JointInfo
    {
        // Index in the skin's joint list (the bone ids in the mesh), -1 if missing.
        int skinIndex = -1;
        // Bind position, in pose space (mirrored, scaled).
        FVec3 bind;
        int parent = -1;
    };

    resource::AssetProxy<ecs::Scene> scene;
    resource::Mesh *mesh = nullptr;
    resource::AssetProxy<resource::Texture> texture;
    std::array<JointInfo, JOINT_COUNT> joints{};
    // Each skin joint's inverse bind matrix, then mirrored and scaled into pose space.
    std::vector<Mat4> toBindSpace;
    // For each skin joint, the humanoid joint it moves with.
    std::vector<int> followers;
    // Humanoid joints the model lacks, stood in for by their parent's skin joint.
    std::array<Bool, JOINT_COUNT> optional{};
    Float headSize = 0.3f;
};
} // namespace evo
