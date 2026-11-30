#pragma once
#include "game/world.h"

namespace evo
{
// Joint positions of the player model in its own frame: x right, y up, z forward, feet on y = 0.
// Index 0 is the right side, 1 the left.
struct PlayerPose
{
    std::array<FVec3, 2> shoulder;
    std::array<FVec3, 2> elbow;
    // Set when an animation places an elbow itself instead of letting it bend naturally.
    std::array<Bool, 2> elbowSet{};
    std::array<FVec3, 2> hand;
    std::array<FVec3, 2> hip;
    std::array<FVec3, 2> knee;
    std::array<FVec3, 2> foot;
    // The torso runs from the pelvis up to the neck.
    FVec3 pelvis;
    FVec3 neck;
    Float headNod = 0.0f;
    Float headTilt = 0.0f;
    Float headTurn = 0.0f;
    // Whole body: extra turn, sideways lean, lying on its back (0 to 1), lift and size.
    Float spin = 0.0f;
    Float roll = 0.0f;
    Float lie = 0.0f;
    Float lift = 0.0f;
    Float scale = 1.0f;
    // Where the gun sits; hidden while acting something out.
    Bool showGun = true;
    FVec3 gun;
    // Reloading: the gun tips by this much (radians, muzzle up), and how far along it is (0 to 1).
    Float gunTilt = 0.0f;
    Float reload = -1.0f;
    // Melee: the finisher's tool (lightsaber, probe or pump) in the left hand, from the grip to
    // its tip.
    Bool blade = false;
    FVec3 bladeTip;
    // Lightsaber finisher: limbs cut off (bits: right arm, left arm, right leg, left leg).
    UInt8 severed = 0;
    // Air pump finisher: how swollen (0 to 1), and the attacker's pump handle (0 down, 1 up).
    Float swell = 0.0f;
    Float pumpHandle = -1.0f;
};

[[nodiscard]]
PlayerPose ComputePose(const Player &player);

// How far `player` is through reloading the gun in hand, 0 to 1, or -1 when not reloading.
[[nodiscard]]
Float ReloadProgress(const Player &player);

// Turns a point in pose space into the world for a player standing at `base` facing `yaw`.
[[nodiscard]]
FVec3 PoseToWorld(const PlayerPose &pose, const FVec3 &base, Float yaw, const FVec3 &point);
} // namespace evo
