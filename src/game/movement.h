#pragma once
#include "game/arena.h"
#include "game/math_util.h"

namespace evo
{
constexpr Float PLAYER_HALF_WIDTH = 0.4f;
constexpr Float PLAYER_HEIGHT = 1.8f;
constexpr Float PLAYER_EYE_HEIGHT = 1.6f;
constexpr Float PLAYER_HEAD_LINE = 1.42f;
constexpr Float PLAYER_GRAVITY = 24.0f;

enum class DodgeDirection : UInt8
{
    NONE,
    FORWARD,
    BACK,
    LEFT,
    RIGHT
};

struct MoveState
{
    FVec3 position;
    FVec3 velocity;
    Bool onGround = false;
    UInt8 airJumps = 0;
    Float dodgeCooldown = 0.0f;
    Float padCooldown = 0.0f;
    Bool wallRunning = false;
    Float wallRunTime = 0.0f;
    // Outward normal of the wall being run on (or last left); zero when none.
    FVec3 wallNormal;
    // The wall last run on can't be run on again until the player lands or touches another wall.
    FVec3 lastWallNormal;
};

struct MoveInput
{
    Float forward = 0.0f;
    Float right = 0.0f;
    Float yaw = 0.0f;
    Bool jump = false;
    DodgeDirection dodge = DodgeDirection::NONE;
    Bool allowWallRun = false;
    // Status effects: gravity is scaled (negative floats upward, capped at `maxRise`), and `push`
    // is an extra acceleration (black holes).
    Float gravityScale = 1.0f;
    Float maxRise = 1000.0f;
    FVec3 push;
    // Running speed multiplier (power-ups).
    Float speedScale = 1.0f;
    // Ground friction multiplier (low: skidding on a banana peel).
    Float friction = 1.0f;
    // Bots: holding the sprint key (only the Maw can sprint; see World::StatusMove).
    Bool sprint = false;
};

struct MoveEvents
{
    Bool jumped = false;
    Bool doubleJumped = false;
    Bool dodged = false;
    Bool launched = false;
    Bool wallRunStarted = false;
    Bool wallJumped = false;
    Float landingSpeed = 0.0f;
};

primitive::AxisAlignedBox PlayerBounds(const FVec3 &feet_position);

FVec3 EyePosition(const MoveState &state);

void StepMovement(
    MoveState &state, const MoveInput &input, Float delta_seconds, const Arena &arena,
    MoveEvents &events
);
} // namespace evo
