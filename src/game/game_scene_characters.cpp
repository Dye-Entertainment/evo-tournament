#include "game/game_scene.h"
#include "game/player_pose.h"

namespace evo
{
namespace
{
// The frames the body parts hang off, in pose space.
struct Frames
{
    FVec3 torsoUp;
    FVec3 torsoRight;
    FVec3 torsoForward;
    FVec3 chest;
    FVec3 headUp;
    FVec3 headForward;
    FVec3 headRight;
    FVec3 headCenter;
};

Frames ComputeFrames(const PlayerPose &pose)
{
    Frames f;
    f.torsoUp = math::GetNormalized(pose.neck - pose.pelvis);
    f.torsoRight = math::GetNormalized(pose.shoulder[0] - pose.shoulder[1]);
    f.torsoForward = math::GetCrossProduct(f.torsoRight, f.torsoUp);
    f.chest = pose.pelvis + f.torsoUp * 0.27f;
    f.headUp = math::GetNormalized(f.torsoUp * std::cos(pose.headNod) - f.torsoForward * std::sin(pose.headNod) +
                                   f.torsoRight * std::sin(pose.headTilt));
    f.headCenter = pose.neck + f.headUp * 0.17f;
    const FVec3 flat = f.torsoForward * std::cos(pose.headTurn) + f.torsoRight * std::sin(pose.headTurn);
    f.headForward = math::GetNormalized(flat - f.headUp * math::GetDotProduct(flat, f.headUp));
    f.headRight = math::GetNormalized(math::GetCrossProduct(f.headUp, f.headForward));
    return f;
}

} // namespace

void GameScene::DrawBody(BodyDraw &body)
{
    const PlayerPose &pose = *body.pose;
    const Frames frames = ComputeFrames(pose);
    body.chestWorld = PoseToWorld(pose, body.base, body.yaw, frames.chest);
    body.headWorld = PoseToWorld(pose, body.base, body.yaw, frames.headCenter);

    const CharacterId character = CharacterFromIndex(body.player->character);
    const CharacterRig &rig = rigs[static_cast<size_t>(character)];
    if (rig.IsLoaded())
    {
        // The character's model, skinned on the GPU. Status effects tint it.
        std::vector<Mat4> bones;
        FVec3 head_forward;
        rig.Pose(pose, body.base, body.yaw, bones, body.headWorld, head_forward);
        FVec3 tint{1.0f, 1.0f, 1.0f};
        Float emissive = 0.0f;
        if (body.zombie)
        {
            tint = {0.55f, 0.85f, 0.45f};
        }
        if (body.frozen)
        {
            tint = {0.7f, 0.9f, 1.15f};
            emissive = 0.12f;
        }
        else if (body.dancing)
        {
            tint = math::GetLerp(FVec3{1.0f, 1.0f, 1.0f}, body.suit, 0.45f);
            emissive = body.suitGlow * 0.25f;
        }
        renderer.DrawSkinned(rig.GetMesh(), rig.GetTexture(), bones, body.base, tint, emissive,
                             body.cloth);
        if (body.zombie)
        {
            // Red eyes, blazing mid-jumpscare.
            const FVec3 right = math::GetNormalized(math::GetCrossProduct(FVec3{0.0f, 1.0f, 0.0f}, head_forward));
            const Float scare = body.scare >= 0.0f ? math::Clamp(body.scare / 0.12f, 0.0f, 1.0f) : 0.0f;
            for (const Float side : {-1.0f, 1.0f})
            {
                const FVec3 eye = body.headWorld + head_forward * (0.2f * pose.scale) + right * (0.08f * side * pose.scale);
                renderer.DrawShape(MeshShape::SPHERE, eye, FVec3{0.06f, 0.05f, 0.04f} * (pose.scale * (1.0f + scare)),
                                   {1.0f, 0.1f, 0.05f}, 1.0f);
                renderer.DrawGlow(eye, (0.08f + 0.1f * scare) * pose.scale, {1.0f, 0.1f, 0.05f}, 0.5f + 0.4f * scare);
            }
        }
    }
}
} // namespace evo
