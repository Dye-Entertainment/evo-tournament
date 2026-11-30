#pragma once
#include "game/math_util.h"

#include "compiled/warning_off.h"
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace evo
{
enum class PickupKind : UInt8
{
    HEALTH,
    MEGA_HEALTH,
    ARMOR,
    WEAPON_NOVA,
    WEAPON_RAIL,
    AMMO_RIFLE,
    AMMO_NOVA,
    AMMO_RAIL,
    WEAPON_SCATTER,
    WEAPON_DUBSTEP,
    WEAPON_PEEL,
    AMMO_SCATTER,
    AMMO_DUBSTEP,
    AMMO_PEEL,
    GRENADES,
    MINES,
    WEAPON_CRICKET,
    AMMO_CRICKET,
    WEAPON_GRAV,
    WEAPON_SHRINK,
    WEAPON_SWAP,
    WEAPON_SINGULARITY,
    WEAPON_FREEZE,
    WEAPON_CLUCKER,
    // Only ever dropped from the sky (see World::StepDrops).
    WEAPON_BEES,
    WEAPON_ANVIL,
    WEAPON_POLYMORPH,
    WEAPON_BOWLING,
    WEAPON_RECTIFIER,
    // Guns a slain monster leaves behind.
    WEAPON_GAZE,
    WEAPON_BUDDY,
    WEAPON_JELLY,
    POWER_TITAN,
    POWER_RAMPAGE,
    POWER_OVERKILL,
    POWER_LASER,
    POWER_GLUTTON,
    POWER_METEOR,
    POWER_MAW,
    COUNT
};

[[nodiscard]]
inline Bool IsPowerPickup(const PickupKind kind)
{
    return kind >= PickupKind::POWER_TITAN && kind < PickupKind::COUNT;
}

inline Bool IsAmmoPickup(const PickupKind kind)
{
    return kind == PickupKind::AMMO_RIFLE || kind == PickupKind::AMMO_NOVA || kind == PickupKind::AMMO_RAIL ||
           kind == PickupKind::AMMO_SCATTER || kind == PickupKind::AMMO_DUBSTEP || kind == PickupKind::AMMO_PEEL ||
           kind == PickupKind::AMMO_CRICKET;
}

// A slain monster's gun: lies where it died instead of falling from the sky.
inline Bool IsMonsterGun(const PickupKind kind)
{
    return kind >= PickupKind::WEAPON_GAZE && kind <= PickupKind::WEAPON_JELLY;
}

// Selectable levels. The id travels over the network, so keep the order stable.
enum class ArenaId : UInt8
{
    BASTION,
    FOUNDRY,
    FROSTSPIRE,
    // A big walled town: room to run in Infected.
    QUARANTINE,
    COUNT
};

constexpr int ARENA_COUNT = static_cast<int>(ArenaId::COUNT);

[[nodiscard]]
const Char *ArenaName(ArenaId id);

[[nodiscard]]
const Char *ArenaDescription(ArenaId id);

struct ArenaBox
{
    primitive::AxisAlignedBox bounds;
    FVec3 color;
    // 1 draws the panel pattern, 0 draws a plain (usually glowing) surface.
    Float grid = 1.0f;
    // How much the surface glows on its own (0..1). Glowing boxes also light their surroundings.
    Float glow = 0.0f;
    // Decorative trims don't block players, shots or particles.
    Bool solid = true;
};

// A light baked into the level geometry, with shadows from the level boxes.
struct ArenaLight
{
    FVec3 position;
    FVec3 color;
    Float radius = 10.0f;
};

// The look of a level: sky, fog and lighting.
struct ArenaTheme
{
    FVec3 skyZenith{0.07f, 0.06f, 0.20f};
    FVec3 skyHorizon{0.95f, 0.45f, 0.30f};
    FVec3 groundAmbient{0.20f, 0.17f, 0.15f};
    FVec3 skyAmbient{0.30f, 0.32f, 0.40f};
    FVec3 sunDirection{0.35f, 0.85f, 0.25f};
    FVec3 sunColor{0.85f, 0.78f, 0.68f};
    FVec3 fogColor{0.32f, 0.24f, 0.30f};
    Float fogDensity = 0.012f;
    Float stars = 0.0f;
    Float aurora = 0.0f;
    Float clouds = 0.5f;
    Float embers = 0.0f;
};

struct JumpPad
{
    primitive::AxisAlignedBox trigger;
    FVec3 launchVelocity;
    // Launch pads aim at a spot; the self-test checks that they get there.
    Bool aimed = false;
    FVec3 landing;
};

struct SpawnPoint
{
    FVec3 position;
    Float yaw = 0.0f;
};

struct PickupSpot
{
    PickupKind kind;
    FVec3 position;
};

struct Waypoint
{
    FVec3 position;
    std::vector<int> links;
};

enum class HazardKind : UInt8
{
    // A pit of lava sunk into the floor: burns anyone standing in it.
    LAVA,
    // A floor plate that shoots spikes up every few seconds.
    SPIKES,
    // A huge serpent that roams the ground floor and hunts players it sees: when someone is in
    // front of its head it rears up, then snaps shut and eats them.
    MAW
};

struct Hazard
{
    HazardKind kind = HazardKind::LAVA;
    // Lava and spikes: the area that hurts.
    primitive::AxisAlignedBox area;
    // Floor-level center; for a maw where it starts.
    FVec3 position;
    // Which way a maw starts out facing.
    Float yaw = 0.0f;
    // Spikes: offset into the cycle so traps don't all fire together.
    Float phase = 0.0f;
};

constexpr Float LAVA_DEPTH = 0.9f;
// Spike cycle: down, then the tips rattle as a warning, then they shoot up and hold.
constexpr Float SPIKE_PERIOD = 2.8f;
constexpr Float SPIKE_WARN = 1.6f;
constexpr Float SPIKE_FIRE = 2.1f;
constexpr Float SPIKE_RETRACT = 2.6f;
// The bite reaches a circle in front of the maw's head.
constexpr Float MAW_BITE_RADIUS = 2.5f;
constexpr Float MAW_WINDUP = 0.4f;
constexpr Float MAW_COOLDOWN = 1.2f;
// The serpent: how fast it slithers, and its body (segments trail the head's path).
constexpr Float MAW_ROAM_SPEED = 4.5f;
constexpr Float MAW_HUNT_SPEED = 7.2f;
constexpr Float MAW_SIGHT = 24.0f;
// The Maw can be killed, but it takes a lot: hurting it enrages it for a while, and it charges
// whoever hit it last at double speed.
constexpr int MAW_HEALTH = 1500;
constexpr Float MAW_RAGE_SECONDS = 8.0f;
constexpr Float MAW_RAGE_SPEEDUP = 2.0f;
constexpr int MAW_SEGMENTS = 16;
constexpr Float MAW_SEGMENT_SPACING = 0.8f;
// Playing the Maw: the sprint key makes it this much faster, burning stamina while held.
constexpr Float MAW_SPRINT_SPEEDUP = 1.6f;
constexpr Float MAW_STAMINA_DRAIN = 1.0f / 3.0f;
constexpr Float MAW_STAMINA_REGEN = 1.0f / 6.0f;
constexpr Float MAW_STAMINA_RESTART = 0.3f;

// How far the spikes are out (0 down, 1 fully up) at hazard clock `time`.
[[nodiscard]]
Float SpikeExtension(const Hazard &hazard, Float time);

// Center of the circle a maw bites, at floor level, for a head at `head` facing `yaw`.
[[nodiscard]]
FVec3 MawBiteCenter(const FVec3 &head, Float yaw);

// Mirrors a design-space point across the x and/or z axis (signs of +-1).
inline FVec3 Mirror(const FVec3 &v, const Float sx, const Float sz)
{
    return {v.x * sx, v.y, v.z * sz};
}

struct RayHit
{
    Float distance = 0.0f;
    FVec3 normal;
};

class Arena final
{
  public:
    void Build(ArenaId arena_id);

    [[nodiscard]]
    Bool RayCast(const FVec3 &origin, const FVec3 &direction, Float max_distance, RayHit &hit) const;

    [[nodiscard]]
    Bool HasLineOfSight(const FVec3 &a, const FVec3 &b) const;

    [[nodiscard]]
    Bool IsBlocked(const primitive::AxisAlignedBox &box) const;

    // Waypoints more than `max_rise` above `position` are skipped (there's no climbing up to them).
    [[nodiscard]]
    int FindNearestWaypoint(const FVec3 &position, Bool require_sight, Float max_rise = 1e9f) const;

    [[nodiscard]]
    std::vector<int> FindPath(int from, int to) const;

    ArenaId id = ArenaId::BASTION;
    std::string name;
    ArenaTheme theme;
    std::vector<ArenaBox> boxes;
    std::vector<ArenaLight> lights;
    std::vector<JumpPad> jumpPads;
    std::vector<SpawnPoint> spawnPoints;
    std::vector<PickupSpot> pickupSpots;
    std::vector<Waypoint> waypoints;
    std::vector<Hazard> hazards;
    // The floor slab's full extent (the first box each level adds), kept even when pits split it.
    primitive::AxisAlignedBox bounds;
    // Every level is built at its design size and then stretched this much horizontally.
    Float scale = 1.0f;

  private:
    void Clear();
    void BuildBastion();
    void BuildFoundry();
    void BuildFrostspire();
    void BuildQuarantine();
    void AddBox(const FVec3 &min, const FVec3 &max, const FVec3 &color, Float grid = 1.0f);
    void AddGlow(const FVec3 &min, const FVec3 &max, const FVec3 &color);
    // Stairs of 0.5 m steps along x (or z) that end at `top_edge` and climb in `direction` (+1 or -1).
    void AddStairsX(Float top_edge, Float direction, Float z0, Float z1, int steps, const FVec3 &color);
    void AddStairsZ(Float top_edge, Float direction, Float x0, Float x1, int steps, const FVec3 &color);
    void AddJumpPad(const FVec3 &center, const FVec3 &direction, const FVec3 &color);
    // A pad at `center` (on any floor) that throws players in an arc peaking at height `apex` and
    // coming down at `landing`. Positions are in design units, before the level is stretched.
    void AddLaunchPad(const FVec3 &center, const FVec3 &landing, Float apex, const FVec3 &color);
    // A thin floating platform with its top at `top`, glowing trim along its edges and a light.
    void AddPlatform(const FVec3 &min, const FVec3 &max, const FVec3 &color, const FVec3 &trim);
    void AddSpawn(const FVec3 &position);
    int AddWaypoint(const FVec3 &position);
    void Link(int a, int b);
    void LinkOneWay(int from, int to);
    void ScaleHorizontally(Float factor);
    void AddHazards();
    // Hazard helpers take positions in design units (before scaling) and sizes in metres.
    void AddLavaPit(Float x, Float z, Float half_x, Float half_z);
    void AddSpikes(Float x, Float z, Float half, Float phase);
    void AddMaw(Float x, Float z, Float yaw);
    // Cuts a hole in the floor slab (the boxes whose top is at y = 0).
    void CarveFloor(Float x0, Float z0, Float x1, Float z1);
};
} // namespace evo
