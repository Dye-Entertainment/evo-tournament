#include "game/world.h"
#include "game/bot.h"
#include "game/characters.h"

#include "compiled/warning_off.h"
#include <tuple>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
const WeaponDef WEAPON_DEFS[WEAPON_COUNT] = {
    {"Pulse Rifle", 0.1f, 9, 200, 80, 50, true, 0.012f, 0.0f, 0.0f, 0, 1.2f, 1.0f,
     FVec3{0.25f, 0.9f, 1.0f}},
    {"Nova Launcher", 0.8f, 0, 30, 0, 10, false, 0.0f, 30.0f, 4.0f, 95, 15.0f, 1.0f,
     FVec3{1.0f, 0.55f, 0.1f}},
    {"Rail Lance", 1.25f, 80, 25, 0, 8, true, 0.0f, 0.0f, 0.0f, 0, 5.0f, 1.75f,
     FVec3{0.85f, 0.3f, 1.0f}},
    // Damage and knockback are per pellet.
    {"Scattergun", 0.95f, 8, 36, 0, 12, true, 0.0f, 0.0f, 0.0f, 0, 1.1f, 1.25f,
     FVec3{1.0f, 0.82f, 0.25f}, 12, 0.075f},
    // A beam fired in ticks: hold it on someone until the lock completes and they dance, then explode.
    {"Dubstep Gun", 0.1f, 0, 60, 0, 25, true, 0.0f, 0.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.35f, 1.0f, 0.55f}, 1, 0.0f, ProjectileKind::BASS},
    // Lobs banana peels that lie where they land; anyone who steps on one slips, spins and skids.
    {"Banana Peel Mortar", 0.6f, 20, 60, 0, 20, false, 0.0f, 19.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{1.0f, 0.86f, 0.2f}, 1, 0.0f, ProjectileKind::PEEL},
    // Tiny gun, tiny pellet, enormous blast: throws the target across the arena and the shooter
    // backwards.
    {"Cricket", 0.9f, 0, 10, 0, 4, false, 0.0f, 75.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.75f, 0.88f, 1.0f}, 1, 0.0f, ProjectileKind::CRICKET},
    // A slow orb that sets everyone near its burst floating, then slams them down.
    {"Grav Lifter", 1.0f, 0, 12, 0, 5, false, 0.0f, 24.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.78f, 0.5f, 1.0f}, 1, 0.0f, ProjectileKind::GRAV},
    // Shrinks the target: tiny, weak, and squashable.
    {"Shrink Ray", 0.7f, 10, 20, 0, 8, true, 0.0f, 0.0f, 0.0f, 0, 2.0f, 1.0f,
     FVec3{1.0f, 0.45f, 0.85f}},
    // Swaps places (and momentum) with whoever it hits.
    {"Switcheroo", 1.2f, 0, 10, 0, 5, true, 0.0f, 0.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.3f, 1.0f, 0.8f}},
    // Lobs a black hole that pulls everyone in, then collapses with a bang.
    {"Singularity", 2.0f, 0, 6, 0, 3, false, 0.0f, 20.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.35f, 0.4f, 1.0f}, 1, 0.0f, ProjectileKind::SINGULARITY},
    // Freezes the target solid; a frozen player shatters from any decent hit.
    {"Freeze Ray", 1.0f, 15, 20, 0, 8, true, 0.0f, 0.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.55f, 0.85f, 1.0f}},
    // Launches homing exploding chickens.
    {"Cluckbuster", 0.75f, 0, 16, 0, 6, false, 0.0f, 15.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{1.0f, 0.92f, 0.55f}, 1, 0.0f, ProjectileKind::CHICKEN},
    // Shakes out a cloud of angry bees (damage is per sting) that chase the nearest enemy.
    {"Beezooka", 0.55f, 7, 30, 0, 12, false, 0.0f, 14.0f, 0.0f, 0, 0.5f, 1.0f,
     FVec3{1.0f, 0.78f, 0.1f}, 1, 0.0f, ProjectileKind::BEE},
    // Marks a spot; an anvil drops out of the sky onto it and flattens whoever is underneath.
    {"Anvil Caller", 1.3f, 0, 10, 0, 5, false, 0.0f, 0.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.62f, 0.66f, 0.75f}, 1, 0.0f, ProjectileKind::ANVIL},
    // Turns the target into a chicken: it can't fight back, and any hit kills it.
    {"Poultry Ray", 0.9f, 0, 12, 0, 6, true, 0.0f, 0.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{1.0f, 0.55f, 0.2f}},
    // Rolls a bowling ball that flattens everyone in its way.
    {"Strike Cannon", 1.1f, 0, 10, 0, 5, false, 0.0f, 24.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.3f, 0.5f, 1.0f}, 1, 0.0f, ProjectileKind::BOWLING},
    // Monster guns. Gazer Eye: a charged ray that kills everyone it passes through.
    {"Gazer Eye", 1.6f, 0, 8, 0, 4, true, 0.0f, 0.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{1.0f, 0.25f, 0.3f}},
    // Boomer Pack: lets loose a walking bomb that hunts the nearest enemy.
    {"Boomer Pack", 1.0f, 0, 8, 0, 4, false, 0.0f, 10.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{1.0f, 0.42f, 0.1f}, 1, 0.0f, ProjectileKind::BUDDY},
    // Thumper Cannon: a jelly cube that hops after enemies, crushing on every landing.
    {"Thumper Cannon", 1.4f, 0, 8, 0, 4, false, 0.0f, 15.0f, 0.0f, 0, 0.0f, 1.0f,
     FVec3{0.35f, 1.0f, 0.3f}, 1, 0.0f, ProjectileKind::JELLY},
};

const BlastDef BLAST_DEFS[static_cast<int>(ProjectileKind::COUNT)] = {
    {4.0f, 95, 15.0f, DamageSource::NOVA},
    // A dancer going off.
    {3.8f, 80, 18.0f, DamageSource::DUBSTEP},
    {6.0f, 150, 22.0f, DamageSource::GRENADE},
    {5.0f, 160, 24.0f, DamageSource::MINE},
    {0.0f, 0, 0.0f, DamageSource::PEEL},
    {3.4f, 70, 36.0f, DamageSource::CRICKET},
    // The grav field: barely hurts, but everyone in it floats.
    {6.0f, 10, 0.0f, DamageSource::GRAV},
    {5.5f, 110, 22.0f, DamageSource::SINGULARITY},
    {3.6f, 85, 14.0f, DamageSource::CLUCKER},
    {0.0f, 0, 0.0f, DamageSource::BEES},
    // The anvil's landing shockwave (a direct hit kills outright).
    {3.4f, 60, 14.0f, DamageSource::ANVIL},
    {0.0f, 0, 0.0f, DamageSource::BOWLING},
    {5.5f, 160, 24.0f, DamageSource::BOOMER},
    // A Meteor Boots crater: kills everyone near the landing (but not the jumper).
    {8.5f, 400, 30.0f, DamageSource::METEOR},
    // A Boomer Pack bomb.
    {5.0f, 150, 24.0f, DamageSource::BUDDY},
    // A jelly cube landing: crushes up close, shoves everyone further out.
    {6.0f, 130, 18.0f, DamageSource::JELLY},
    // Zombie vomit doesn't hurt; it slows (see StepProjectiles).
    {0.0f, 0, 0.0f, DamageSource::RIFLE},
};

// Magazine size and reload time per weapon (in WeaponId order): the stronger, the slower.
constexpr Int16 MAGAZINES[WEAPON_COUNT] = {30, 4, 3, 6, 40, 6, 2, 3, 5, 3, 1, 4, 4, 4, 2, 3, 2, 1, 2, 2};
constexpr Float RELOAD_TIMES[WEAPON_COUNT] = {1.2f, 2.0f, 2.6f, 2.0f, 2.4f, 1.8f, 2.2f, 2.4f, 1.8f, 2.2f, 4.0f,
                                              2.2f, 2.4f, 2.4f, 3.2f, 3.0f, 3.0f, 4.5f, 3.5f, 3.8f};

constexpr Float GAZE_CHARGE = 0.7f;
constexpr Float BUDDY_SPEED = 7.5f;
constexpr Float BUDDY_LIFETIME = 8.0f;
constexpr Float BUDDY_TRIGGER = 2.5f;
constexpr Float BUDDY_FUSE = 0.6f;
constexpr int JELLY_LANDINGS = 3;
constexpr Float JELLY_HOP_TIME = 0.9f;

constexpr Float GRAVITY = 18.0f;
constexpr Float THROW_COOLDOWN = 0.6f;
constexpr Float GRENADE_FUSE = 2.4f;
constexpr Float CRICKET_LIFETIME = 1.5f;
constexpr Float GRAV_LIFETIME = 3.0f;
constexpr Float CHICKEN_LIFETIME = 5.0f;
constexpr Float CHICKEN_TURN_RATE = 2.6f;
constexpr Float CHICKEN_SIGHT = 30.0f;
constexpr Float BEE_LIFETIME = 3.5f;
constexpr int BEES_PER_SHOT = 5;
constexpr Float BEE_TURN_RATE = 5.0f;
constexpr Float BOWLING_LIFETIME = 6.0f;
// A bowling ball only flattens people while it's still going this fast.
constexpr Float BOWLING_KILL_SPEED = 6.0f;
constexpr Float ANVIL_DROP_HEIGHT = 10.0f;
// The Anvil Caller locks onto anyone within this angle of the aim (radians), up to this far away,
// and the anvil drifts after them while it falls, a bit slower than they can run.
constexpr Float ANVIL_LOCK_ANGLE = 0.14f;
constexpr Float ANVIL_LOCK_RANGE = 70.0f;
constexpr Float ANVIL_DRIFT_SPEED = 6.5f;
// Floating rises this fast at most, and the slam comes down this fast.
constexpr Float FLOAT_RISE = 4.5f;
// Black hole core: where it hurts, how much, and how often.
constexpr Float CORE_RADIUS = 1.8f;
constexpr Int16 CORE_DAMAGE = 9;
constexpr Float CORE_TICK = 0.2f;
constexpr Float MINE_ARM_SECONDS = 0.7f;
constexpr Float MINE_TRIGGER_RADIUS = 2.6f;
constexpr Float MINE_LIFETIME = 120.0f;
constexpr Float PEEL_FLIGHT = 3.0f;
constexpr Float PEEL_LIFETIME = 30.0f;
constexpr Float PEEL_ARM = 0.4f;
// Your own peels can get you too, once you've had a moment to step away.
constexpr Float PEEL_OWNER_SAFE = 1.5f;
constexpr Float PEEL_TRIGGER = 0.85f;
constexpr int MAX_PEELS = 10;
constexpr Float SLIP_SPEED = 14.0f;
constexpr Int16 SLIP_DAMAGE = 25;

const FVec3 PLAYER_COLORS[MAX_PLAYERS] = {
    {0.20f, 0.55f, 1.00f}, {1.00f, 0.25f, 0.20f}, {0.25f, 0.90f, 0.35f},
    {1.00f, 0.80f, 0.15f}, {0.75f, 0.30f, 1.00f}, {1.00f, 0.50f, 0.10f},
    {0.10f, 0.90f, 0.90f}, {1.00f, 0.40f, 0.70f}, {0.65f, 0.85f, 0.25f},
    {0.95f, 0.95f, 0.95f}, {0.55f, 0.35f, 0.20f}, {0.40f, 0.40f, 0.95f},
};

constexpr Float EVENT_LOG_SECONDS = 1.0f;
constexpr Float PICKUP_RADIUS = 1.3f;
constexpr Float MATCH_END_SECONDS = 10.0f;
constexpr Float MAX_TRACE_DISTANCE = 250.0f;
constexpr UInt8 NO_PLAYER = 255;

UInt8 ToEventPlayer(const int player_id)
{
    return player_id < 0 ? NO_PLAYER : static_cast<UInt8>(player_id);
}
} // namespace

const WeaponDef &GetWeaponDef(const WeaponId weapon)
{
    return WEAPON_DEFS[static_cast<int>(weapon) % WEAPON_COUNT];
}

FVec3 CricketRecoil(const FVec3 &direction)
{
    FVec3 push = direction * -CRICKET_RECOIL;
    push.y = std::max(push.y, 0.0f) + 3.0f;
    return push;
}

const BlastDef &GetBlastDef(const ProjectileKind kind)
{
    return BLAST_DEFS[static_cast<int>(kind) % static_cast<int>(ProjectileKind::COUNT)];
}

const Char *DamageSourceName(const DamageSource source)
{
    switch (source)
    {
    case DamageSource::NOVA:
        return "NOVA";
    case DamageSource::RAIL:
        return "RAIL";
    case DamageSource::SCATTER:
        return "SCATTER";
    case DamageSource::DUBSTEP:
        return "DUBSTEP";
    case DamageSource::PEEL:
        return "BANANA PEEL";
    case DamageSource::INFECTED:
        return "INFECTED";
    case DamageSource::CRICKET:
        return "CRICKET";
    case DamageSource::GRENADE:
        return "GRENADE";
    case DamageSource::MINE:
        return "MINE";
    case DamageSource::LAVA:
        return "LAVA";
    case DamageSource::SPIKES:
        return "SPIKES";
    case DamageSource::MAW:
        return "MAW";
    case DamageSource::GRAV:
        return "GRAV";
    case DamageSource::SHRINK:
        return "SHRINK";
    case DamageSource::SWAP:
        return "SWAP";
    case DamageSource::SINGULARITY:
        return "SINGULARITY";
    case DamageSource::FREEZE:
        return "FREEZE";
    case DamageSource::CLUCKER:
        return "CLUCK";
    case DamageSource::MELEE:
        return "LIGHTSABER";
    case DamageSource::SQUASH:
        return "SQUASH";
    case DamageSource::SHATTER:
        return "SHATTER";
    case DamageSource::BEES:
        return "BEES";
    case DamageSource::ANVIL:
        return "ANVIL";
    case DamageSource::POLYMORPH:
        return "CLUCKED";
    case DamageSource::BOWLING:
        return "STRIKE";
    case DamageSource::RECTIFIER:
        return "RECTIFIED";
    case DamageSource::PUMP:
        return "PUMPED";
    case DamageSource::GAZE:
        return "GAZER EYE";
    case DamageSource::BUDDY:
        return "BOOMER PACK";
    case DamageSource::JELLY:
        return "THUMPER CANNON";
    case DamageSource::GAZER:
        return "GAZER";
    case DamageSource::BOOMER:
        return "BOOMER";
    case DamageSource::THUMPER:
        return "THUMPER";
    case DamageSource::STOMP:
        return "STOMP";
    case DamageSource::RAMPAGE:
        return "RAMPAGE";
    case DamageSource::LASER:
        return "LASER EYES";
    case DamageSource::DEVOUR:
        return "DEVOURED";
    case DamageSource::METEOR:
        return "METEOR";
    default:
        return "PULSE";
    }
}

Bool IsExplosive(const DamageSource source)
{
    return source == DamageSource::NOVA || source == DamageSource::DUBSTEP || source == DamageSource::CRICKET ||
           source == DamageSource::GRENADE || source == DamageSource::MINE || source == DamageSource::SINGULARITY ||
           source == DamageSource::CLUCKER || source == DamageSource::BOOMER || source == DamageSource::METEOR ||
           source == DamageSource::THUMPER || source == DamageSource::ANVIL || source == DamageSource::STOMP ||
           source == DamageSource::RAMPAGE || source == DamageSource::BOWLING || source == DamageSource::DEVOUR ||
           source == DamageSource::GAZE || source == DamageSource::BUDDY || source == DamageSource::JELLY ||
           source == DamageSource::PUMP;
}

FVec3 DamageSourceColor(const DamageSource source)
{
    if (source == DamageSource::GRENADE)
    {
        return {1.0f, 0.65f, 0.2f};
    }
    if (source == DamageSource::MINE)
    {
        return {1.0f, 0.2f, 0.15f};
    }
    if (source == DamageSource::LAVA)
    {
        return {1.0f, 0.45f, 0.1f};
    }
    if (source == DamageSource::SPIKES)
    {
        return {0.75f, 0.75f, 0.8f};
    }
    if (source == DamageSource::MAW)
    {
        return {0.85f, 0.2f, 0.45f};
    }
    if (source == DamageSource::MELEE)
    {
        return FinisherColor(FinisherId::SABER);
    }
    if (source == DamageSource::RECTIFIER)
    {
        return FinisherColor(FinisherId::RECTIFIER);
    }
    if (source == DamageSource::PUMP)
    {
        return FinisherColor(FinisherId::PUMP);
    }
    if (source == DamageSource::SQUASH)
    {
        return GetWeaponDef(WeaponId::SHRINK).color;
    }
    if (source == DamageSource::SHATTER)
    {
        return GetWeaponDef(WeaponId::FREEZE).color;
    }
    switch (source)
    {
    case DamageSource::GAZER:
        return {1.0f, 0.2f, 0.3f};
    case DamageSource::BOOMER:
        return {1.0f, 0.4f, 0.1f};
    case DamageSource::THUMPER:
        return {0.4f, 1.0f, 0.35f};
    case DamageSource::STOMP:
        return PowerColor(PowerKind::TITAN);
    case DamageSource::RAMPAGE:
        return PowerColor(PowerKind::RAMPAGE);
    case DamageSource::LASER:
        return PowerColor(PowerKind::LASER);
    case DamageSource::DEVOUR:
        return PowerColor(PowerKind::GLUTTON);
    case DamageSource::METEOR:
        return PowerColor(PowerKind::METEOR);
    default:
        break;
    }
    return GetWeaponDef(static_cast<WeaponId>(source)).color;
}

const Char *FinisherName(const FinisherId finisher)
{
    switch (finisher)
    {
    case FinisherId::RECTIFIER:
        return "RECTIFIER";
    case FinisherId::PUMP:
        return "AIR PUMP";
    default:
        return "LIGHTSABER";
    }
}

const Char *FinisherDescription(const FinisherId finisher)
{
    switch (finisher)
    {
    case FinisherId::RECTIFIER:
        return "A probe with a tongue on the tip. Up the behind it goes, and off they fly like a firework.";
    case FinisherId::PUMP:
        return "A hose down the throat and five big pumps: they swell up like a balloon until they pop.";
    default:
        return "Four quick slashes take the arms and legs off, one by one, before the torso drops.";
    }
}

FVec3 FinisherColor(const FinisherId finisher)
{
    switch (finisher)
    {
    case FinisherId::RECTIFIER:
        return {1.0f, 0.35f, 0.75f};
    case FinisherId::PUMP:
        return {0.35f, 0.75f, 1.0f};
    default:
        return {1.0f, 0.3f, 0.3f};
    }
}

Float FinisherSeconds(const FinisherId finisher)
{
    switch (finisher)
    {
    case FinisherId::RECTIFIER:
        // The stab, then the fuse fizzing until lift-off.
        return RECTIFIER_STAB + 0.55f;
    case FinisherId::PUMP:
        return PUMP_HOSE + PUMP_STROKE * static_cast<Float>(PUMP_STROKES) + 0.25f;
    default:
        // The four cuts, the torso dropping, a beat.
        return SABER_FIRST_CUT + SABER_CUT_GAP * static_cast<Float>(LIMB_COUNT - 1) + 0.6f;
    }
}

UInt8 SeveredLimbs(const Float finish_time)
{
    UInt8 severed = 0;
    for (int limb = 0; limb < LIMB_COUNT; ++limb)
    {
        if (finish_time >= SABER_FIRST_CUT + SABER_CUT_GAP * static_cast<Float>(limb))
        {
            severed = static_cast<UInt8>(severed | (1U << limb));
        }
    }
    return severed;
}

Float PumpSwell(const Float finish_time)
{
    // Each stroke's push swells them a step more.
    const Float strokes = (finish_time - PUMP_HOSE) / PUMP_STROKE;
    if (strokes <= 0.0f)
    {
        return 0.0f;
    }
    const Float whole = std::floor(strokes);
    const Float part = strokes - whole;
    const Float pushed = part < 0.5f ? 0.0f : (part - 0.5f) * 2.0f;
    return math::Clamp((whole + pushed) / static_cast<Float>(PUMP_STROKES), 0.0f, 1.0f);
}

Float PumpHandle(const Float finish_time)
{
    const Float strokes = (finish_time - PUMP_HOSE) / PUMP_STROKE;
    if (strokes <= 0.0f || strokes >= static_cast<Float>(PUMP_STROKES))
    {
        return 0.0f;
    }
    // Pull up, then push down hard.
    const Float part = strokes - std::floor(strokes);
    return part < 0.5f ? std::sin(part * math::PI) : std::cos((part - 0.5f) * math::PI);
}

FVec3 PelletDirection(const FVec3 &direction, const UInt32 seed, const int pellet, const Float spread)
{
    if (pellet == 0 || spread <= 0.0f)
    {
        return direction;
    }
    const FVec3 up_hint = std::fabs(direction.y) > 0.95f ? FVec3{1, 0, 0} : FVec3{0, 1, 0};
    const FVec3 right = math::GetNormalized(math::GetCrossProduct(up_hint, direction));
    const FVec3 up = math::GetCrossProduct(direction, right);
    const UInt32 key = seed * 2654435761U + static_cast<UInt32>(pellet) * 40503U + 7U;
    const Float angle = static_cast<Float>(math::GetHash(key) & 0xFFFF) / 65535.0f * 6.2831853f;
    // Square root keeps the pellets evenly spread over the cone instead of bunched in the middle.
    const Float radius =
        std::sqrt(static_cast<Float>(math::GetHash(key ^ 0x9E3779B9U) & 0xFFFF) / 65535.0f) * spread;
    return math::GetNormalized(direction + right * (std::cos(angle) * radius) + up * (std::sin(angle) * radius));
}

FVec3 PlayerColor(const UInt8 color_index)
{
    return PLAYER_COLORS[color_index % MAX_PLAYERS];
}

Float PickupRespawnTime(const PickupKind kind)
{
    switch (kind)
    {
    case PickupKind::HEALTH:
        return 20.0f;
    case PickupKind::MEGA_HEALTH:
        return 50.0f;
    case PickupKind::ARMOR:
        return 30.0f;
    case PickupKind::WEAPON_NOVA:
    case PickupKind::WEAPON_RAIL:
    case PickupKind::WEAPON_SCATTER:
    case PickupKind::WEAPON_DUBSTEP:
    case PickupKind::WEAPON_PEEL:
        return 12.0f;
    case PickupKind::WEAPON_CRICKET:
    case PickupKind::WEAPON_SINGULARITY:
        return 20.0f;
    case PickupKind::WEAPON_GRAV:
    case PickupKind::WEAPON_SHRINK:
    case PickupKind::WEAPON_SWAP:
    case PickupKind::WEAPON_FREEZE:
    case PickupKind::WEAPON_CLUCKER:
        return 15.0f;
    case PickupKind::GRENADES:
        return 18.0f;
    case PickupKind::MINES:
        return 25.0f;
    default:
        return 15.0f;
    }
}

const Char *PickupName(const PickupKind kind)
{
    switch (kind)
    {
    case PickupKind::HEALTH:
        return "Health Pack";
    case PickupKind::MEGA_HEALTH:
        return "Mega Health";
    case PickupKind::ARMOR:
        return "Shield Armor";
    case PickupKind::WEAPON_NOVA:
        return "Nova Launcher";
    case PickupKind::WEAPON_RAIL:
        return "Rail Lance";
    case PickupKind::AMMO_RIFLE:
        return "Pulse Cells";
    case PickupKind::AMMO_NOVA:
        return "Nova Charges";
    case PickupKind::AMMO_RAIL:
        return "Rail Slugs";
    case PickupKind::WEAPON_SCATTER:
        return "Scattergun";
    case PickupKind::WEAPON_DUBSTEP:
        return "Dubstep Gun";
    case PickupKind::WEAPON_PEEL:
        return "Banana Peel Mortar";
    case PickupKind::AMMO_SCATTER:
        return "Scatter Shells";
    case PickupKind::AMMO_DUBSTEP:
        return "Bass Cells";
    case PickupKind::WEAPON_CRICKET:
        return "Cricket";
    case PickupKind::AMMO_CRICKET:
        return "Cricket Pellets";
    case PickupKind::AMMO_PEEL:
        return "Banana Peels";
    case PickupKind::WEAPON_GRAV:
        return "Grav Lifter";
    case PickupKind::WEAPON_SHRINK:
        return "Shrink Ray";
    case PickupKind::WEAPON_SWAP:
        return "Switcheroo";
    case PickupKind::WEAPON_SINGULARITY:
        return "Singularity";
    case PickupKind::WEAPON_FREEZE:
        return "Freeze Ray";
    case PickupKind::WEAPON_CLUCKER:
        return "Cluckbuster";
    case PickupKind::GRENADES:
        return "Grenades";
    case PickupKind::MINES:
        return "Proximity Mines";
    case PickupKind::WEAPON_BEES:
        return "Beezooka";
    case PickupKind::WEAPON_ANVIL:
        return "Anvil Caller";
    case PickupKind::WEAPON_POLYMORPH:
        return "Poultry Ray";
    case PickupKind::WEAPON_BOWLING:
        return "Strike Cannon";
    case PickupKind::WEAPON_GAZE:
        return "Gazer Eye";
    case PickupKind::WEAPON_BUDDY:
        return "Boomer Pack";
    case PickupKind::WEAPON_JELLY:
        return "Thumper Cannon";
    case PickupKind::POWER_TITAN:
    case PickupKind::POWER_RAMPAGE:
    case PickupKind::POWER_OVERKILL:
    case PickupKind::POWER_LASER:
    case PickupKind::POWER_GLUTTON:
    case PickupKind::POWER_METEOR:
    case PickupKind::POWER_MAW:
        return PowerName(PowerOf(kind));
    default:
        return "Pickup";
    }
}

void World::Initialize(const MatchSettings &match_settings)
{
    settings = match_settings;
    arena.Build(settings.arena);
    players = {};
    projectiles.clear();
    eventLog.clear();
    newEvents.clear();
    pickups.clear();
    for (const PickupSpot &spot : arena.pickupSpots)
    {
        pickups.push_back(Pickup{spot.kind, spot.position, true, 0.0f});
    }
    match = MatchState{};
    match.timeRemaining = InfectedMode() ? INFECTED_ROUND_SECONDS : settings.timeLimitSeconds;
    time = 0.0f;
    hazardClock = 0.0f;
    monsters.clear();
    drops.clear();
    monsterTimer = 6.0f;
    dropTimer = 4.0f;
    ResetHazards();
}

int World::AddPlayer(const std::string &player_name, const PlayerControl control, const int peer)
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player &player = players[i];
        if (player.active)
        {
            continue;
        }
        player = Player{};
        player.active = true;
        player.control = control;
        player.peer = peer;
        player.name = player_name.substr(0, MAX_NAME_LENGTH);
        player.colorIndex = static_cast<UInt8>(i);
        if (control == PlayerControl::BOT)
        {
            // Each bot that joins gets a character of its own (none of the secret ones).
            static UInt32 bots_added = 0;
            player.character = static_cast<UInt8>(BotCharacter(++bots_added * 7919u + static_cast<UInt32>(i)));
            if (botCharacter >= 0 && botCharacter < CHARACTER_COUNT)
            {
                player.character = static_cast<UInt8>(botCharacter);
            }
            player.finisher = static_cast<UInt8>(math::GetHash(bots_added * 104729u + 17u) % FINISHER_COUNT);
        }
        player.lastHeard = time;
        player.brain.skill = settings.botSkill;
        if (control != PlayerControl::REPLICA)
        {
            HostRespawn(i);
        }
        return i;
    }
    return -1;
}

void World::RemovePlayer(const int player_id)
{
    if (player_id < 0 || player_id >= MAX_PLAYERS)
    {
        return;
    }
    EndFinisher(player_id);
    players[player_id] = Player{};
    // Their shots, grenades and mines leave with them, so nobody who takes the slot gets the kills.
    projectiles.erase(std::remove_if(projectiles.begin(), projectiles.end(),
                                     [player_id](const Projectile &projectile)
                                     { return projectile.owner == player_id; }),
                      projectiles.end());
}

int World::CountPlayers(const PlayerControl control) const
{
    int count = 0;
    for (const Player &player : players)
    {
        if (player.active && player.control == control)
        {
            ++count;
        }
    }
    return count;
}

int World::FindPlayerByPeer(const int peer) const
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (players[i].active && players[i].control == PlayerControl::REMOTE &&
            players[i].peer == peer)
        {
            return i;
        }
    }
    return -1;
}

void World::HostTick(
    const Float delta_seconds, const MoveInput &local_input, const FireRequest &local_fire
)
{
    time += delta_seconds;
    StepMatch(delta_seconds);
    if (InfectedMode() && match.phase == MatchPhase::PLAYING)
    {
        StepInfected(delta_seconds);
    }
    StepPlayers(delta_seconds, local_input, local_fire);
    StepProjectiles(delta_seconds);
    StepPickups(delta_seconds);
    StepHazards(delta_seconds);
    StepChaos(delta_seconds);
    while (!eventLog.empty() && eventLog.front().time < time - EVENT_LOG_SECONDS)
    {
        eventLog.pop_front();
    }
}

Bool World::CanFire(const Player &player) const
{
    if (player.infected)
    {
        // Zombies have no guns: the trigger vomits.
        return player.alive && !Helpless(player) && player.fireCooldown <= 0.0f && match.phase == MatchPhase::PLAYING;
    }
    const int weapon = static_cast<int>(player.weapon);
    return player.alive && !Helpless(player) && player.chickenTimer <= 0.0f && player.fireCooldown <= 0.0f &&
           player.chargeTimer <= 0.0f && player.reloadTimer <= 0.0f && player.power != PowerKind::MAW &&
           player.hasWeapon[weapon] &&
           player.ammo[weapon] > 0 && match.phase == MatchPhase::PLAYING;
}

void World::ConsumeShot(Player &player) const
{
    if (player.infected)
    {
        player.fireCooldown = VOMIT_COOLDOWN;
        return;
    }
    const int weapon = static_cast<int>(player.weapon);
    player.ammo[weapon] = static_cast<Int16>(player.ammo[weapon] - 1);
    player.fireCooldown = GetWeaponDef(player.weapon).fireInterval;
}

FVec3 World::ApplySpread(const Player &player, const FVec3 &direction, const UInt32 seed) const
{
    const Float spread = GetWeaponDef(player.weapon).spread;
    if (spread <= 0.0f)
    {
        return direction;
    }
    const FVec3 up_hint = std::fabs(direction.y) > 0.95f ? FVec3{1, 0, 0} : FVec3{0, 1, 0};
    const FVec3 right = math::GetNormalized(math::GetCrossProduct(up_hint, direction));
    const FVec3 up = math::GetCrossProduct(direction, right);
    const Float a = (static_cast<Float>(math::GetHash(seed) & 0xFFFF) / 65535.0f - 0.5f) * 2.0f;
    const Float b =
        (static_cast<Float>(math::GetHash(seed * 7919U + 17U) & 0xFFFF) / 65535.0f - 0.5f) * 2.0f;
    return math::GetNormalized(direction + (right * (a * spread) + up * (b * spread)));
}

World::TraceResult World::Trace(
    const FVec3 &origin, const FVec3 &direction, const Float max_distance, const int ignore_player
) const
{
    TraceResult result;
    Float best = max_distance;
    RayHit hit;
    if (arena.RayCast(origin, direction, max_distance, hit))
    {
        best = hit.distance;
        result.normal = hit.normal;
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (!player.active || !player.alive || i == ignore_player)
        {
            continue;
        }
        const primitive::AxisAlignedBox bounds =
            primitive::GetExpanded(HitBounds(player), FVec3{0.08f, 0.05f, 0.08f});
        Float distance = 0.0f;
        FVec3 normal;
        if (primitive::IntersectRay(bounds, origin, direction, best, distance, normal) &&
            distance < best)
        {
            best = distance;
            result.hitPlayer = i;
            result.normal = normal;
            const Float hit_height = origin.y + direction.y * distance - player.move.position.y;
            result.headshot = hit_height > PLAYER_HEAD_LINE * (player.shrinkTimer > 0.0f ? SHRINK_SCALE : 1.0f);
        }
    }
    for (size_t m = 0; m < monsters.size(); ++m)
    {
        if (MonsterPresence(monsters[m]) < 0.5f)
        {
            continue;
        }
        Float distance = 0.0f;
        FVec3 normal;
        if (primitive::IntersectRay(MonsterBounds(monsters[m]), origin, direction, best, distance, normal) && distance < best)
        {
            best = distance;
            result.hitPlayer = -1;
            result.hitMonster = static_cast<int>(m);
            result.normal = normal;
            result.headshot = false;
        }
    }
    for (size_t h = 0; h < hazardStates.size() && h < arena.hazards.size(); ++h)
    {
        if (arena.hazards[h].kind != HazardKind::MAW || !MawShootable(hazardStates[h]))
        {
            continue;
        }
        Float distance = 0.0f;
        FVec3 normal;
        if (RayHitsMaw(hazardStates[h], origin, direction, best, distance, normal) && distance < best)
        {
            best = distance;
            result.hitPlayer = -1;
            result.hitMonster = MAW_TARGET + static_cast<int>(h);
            result.normal = normal;
            result.headshot = false;
        }
    }
    result.end = origin + direction * best;
    return result;
}

void World::HostFire(
    const int player_id, const FVec3 &origin, const FVec3 &direction, const UInt32 pellet_seed
)
{
    Player &shooter = players[player_id];
    if (shooter.infected)
    {
        // Projectile vomit: lobbed, splatters where it lands and slows survivors.
        SpawnProjectile(player_id, ProjectileKind::VOMIT, origin + direction * 0.5f,
                        direction * VOMIT_SPEED + FVec3{0.0f, 3.0f, 0.0f}, 3.0f);
        GameEvent event;
        event.type = EventType::VOMIT;
        event.a = static_cast<UInt8>(player_id);
        event.p0 = origin;
        event.p1 = direction;
        EmitEvent(event);
        return;
    }
    const WeaponDef &def = GetWeaponDef(shooter.weapon);
    shooter.fireFlash = 0.08f;
    GameEvent shot;
    shot.type = EventType::SHOT;
    shot.a = static_cast<UInt8>(player_id);
    shot.c = static_cast<UInt8>(shooter.weapon);
    shot.p0 = origin;

    if (def.pellets > 1)
    {
        // All pellets are traced here; clients redraw them from the same seed.
        const UInt8 seed = static_cast<UInt8>(pellet_seed);
        shot.b = seed;
        shot.p1 = origin + direction * 10.0f;
        EmitEvent(shot);
        std::array<int, MAX_PLAYERS> hits{};
        std::array<int, MAX_PLAYERS> head_hits{};
        std::vector<int> monster_hits;
        for (int pellet = 0; pellet < def.pellets; ++pellet)
        {
            const FVec3 pellet_direction = PelletDirection(direction, seed, pellet, def.pelletSpread);
            const TraceResult trace = Trace(origin, pellet_direction, MAX_TRACE_DISTANCE, player_id);
            if (trace.hitPlayer >= 0)
            {
                ++hits[trace.hitPlayer];
                head_hits[trace.hitPlayer] += trace.headshot ? 1 : 0;
            }
            else if (trace.hitMonster >= 0)
            {
                monster_hits.push_back(trace.hitMonster);
            }
        }
        // Back to front, so a monster dying doesn't shift the ones still to be hit.
        std::sort(monster_hits.begin(), monster_hits.end());
        for (auto it = monster_hits.rbegin(); it != monster_hits.rend(); ++it)
        {
            if (static_cast<size_t>(*it) < monsters.size())
            {
                DamageMonster(static_cast<size_t>(*it), player_id, def.damage);
            }
        }
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            if (hits[i] == 0)
            {
                continue;
            }
            const Float amount = static_cast<Float>(def.damage) *
                                 (static_cast<Float>(hits[i] - head_hits[i]) +
                                  static_cast<Float>(head_hits[i]) * def.headshotMultiplier);
            ApplyImpulse(i, direction * (def.knockback * static_cast<Float>(hits[i])));
            // It only counts as a headshot when most of the blast took the head off.
            Damage(i, player_id, static_cast<Int16>(amount + 0.5f), SourceOf(shooter.weapon),
                   head_hits[i] * 2 > def.pellets);
        }
        return;
    }

    if (shooter.weapon == WeaponId::DUBSTEP)
    {
        // The beam snaps to whoever it locks onto. c carries the target (plus one) above the weapon
        // and b how far the lock has come, so everyone can draw the beam and the victim is warned.
        const int target = DubstepTarget(player_id, origin, direction);
        const Bool locked = AdvanceLock(shooter, target);
        if (target >= 0)
        {
            shot.p1 = players[target].move.position + FVec3{0.0f, 1.1f, 0.0f};
            shot.c = static_cast<UInt8>(shot.c | ((target + 1) << 4));
            shot.b = static_cast<UInt8>(std::min(255.0f, shooter.lockTime / DUBSTEP_LOCK_SECONDS * 255.0f));
        }
        else
        {
            shot.p1 = Trace(origin, direction, DUBSTEP_RANGE, player_id).end;
        }
        EmitEvent(shot);
        if (locked)
        {
            shooter.fireCooldown = DUBSTEP_RECHARGE;
            StartDance(target, player_id);
        }
        return;
    }

    if (shooter.weapon == WeaponId::GAZE)
    {
        // Charged: the shot itself goes off a moment later, wherever the shooter is looking then.
        shooter.chargeTimer = GAZE_CHARGE;
        shooter.chargeWeapon = shooter.weapon;
        shot.p1 = origin + direction;
        EmitEvent(shot);
        return;
    }

    if (shooter.weapon == WeaponId::ANVIL)
    {
        // Mark where the shot lands; the anvil appears high above it (under any ceiling) and drops.
        // Aimed at (or close to) someone, it locks on: it appears over them and drifts after them.
        const TraceResult trace = Trace(origin, direction, 90.0f, player_id);
        FVec3 target = trace.end - direction * 0.3f;
        int mark = trace.hitPlayer;
        if (mark < 0)
        {
            Float best_angle = ANVIL_LOCK_ANGLE;
            for (int i = 0; i < MAX_PLAYERS; ++i)
            {
                const Player &other = players[i];
                if (i == player_id || !other.active || !other.alive || SameTeam(player_id, i))
                {
                    continue;
                }
                const FVec3 chest = other.move.position + FVec3{0.0f, 1.0f, 0.0f};
                const FVec3 to = chest - origin;
                const Float distance = math::GetLength(to);
                if (distance < 0.5f || distance > ANVIL_LOCK_RANGE)
                {
                    continue;
                }
                const Float angle =
                    std::acos(math::Clamp(math::GetDotProduct(to * (1.0f / distance), direction), -1.0f, 1.0f));
                if (angle < best_angle && arena.HasLineOfSight(origin, chest))
                {
                    best_angle = angle;
                    mark = i;
                }
            }
        }
        if (mark >= 0 && SameTeam(player_id, mark))
        {
            mark = -1;
        }
        if (mark >= 0)
        {
            target = players[mark].move.position + FVec3{0.0f, 0.3f, 0.0f};
        }
        RayHit floor;
        if (arena.RayCast(target, {0.0f, -1.0f, 0.0f}, 40.0f, floor))
        {
            target.y -= floor.distance;
        }
        Float height = ANVIL_DROP_HEIGHT;
        RayHit ceiling;
        if (arena.RayCast(target + FVec3{0.0f, 0.2f, 0.0f}, {0.0f, 1.0f, 0.0f}, ANVIL_DROP_HEIGHT, ceiling))
        {
            height = std::max(2.5f, ceiling.distance - 0.6f);
        }
        SpawnProjectile(player_id, ProjectileKind::ANVIL, target + FVec3{0.0f, height, 0.0f}, {0.0f, -3.0f, 0.0f}, 6.0f);
        projectiles.back().target = static_cast<Int8>(mark);
        shot.p1 = target;
        EmitEvent(shot);
        return;
    }

    if (def.hitscan)
    {
        const TraceResult trace = Trace(origin, direction, MAX_TRACE_DISTANCE, player_id);
        shot.p1 = trace.end;
        EmitEvent(shot);
        if (trace.hitMonster >= 0)
        {
            // Monsters shrug off the gimmicks but take the hit.
            DamageMonster(static_cast<size_t>(trace.hitMonster), player_id,
                          std::max<Int16>(def.damage, shooter.weapon == WeaponId::RIFLE ? def.damage : 25));
            return;
        }
        if (trace.hitPlayer >= 0 && shooter.weapon == WeaponId::POLYMORPH)
        {
            StartStatus(trace.hitPlayer, player_id, StatusKind::CHICKEN);
            return;
        }
        if (trace.hitPlayer >= 0 && shooter.weapon == WeaponId::SWAP)
        {
            // Trade places, and momentum, with the target.
            Player &target = players[trace.hitPlayer];
            const FVec3 here = shooter.move.position;
            const FVec3 here_velocity = shooter.move.velocity;
            const FVec3 there = target.move.position;
            const FVec3 there_velocity = target.move.velocity;
            target.lastDamageFrom = static_cast<Int16>(player_id);
            target.lastDamageTime = time;
            Warp(player_id, there, there_velocity);
            Warp(trace.hitPlayer, here, here_velocity);
            GameEvent swap;
            swap.type = EventType::SWAP;
            swap.a = static_cast<UInt8>(player_id);
            swap.b = static_cast<UInt8>(trace.hitPlayer);
            swap.p0 = here;
            swap.p1 = there;
            EmitEvent(swap);
            return;
        }
        if (trace.hitPlayer >= 0 && shooter.weapon == WeaponId::SHRINK)
        {
            StartStatus(trace.hitPlayer, player_id, StatusKind::SHRINK);
        }
        if (trace.hitPlayer >= 0 && shooter.weapon == WeaponId::FREEZE)
        {
            Damage(trace.hitPlayer, player_id, def.damage, DamageSource::FREEZE, false);
            StartStatus(trace.hitPlayer, player_id, StatusKind::FREEZE);
            return;
        }
        if (trace.hitPlayer >= 0)
        {
            const Float multiplier = trace.headshot ? def.headshotMultiplier : 1.0f;
            const auto amount = static_cast<Int16>(static_cast<Float>(def.damage) * multiplier);
            ApplyImpulse(trace.hitPlayer, direction * def.knockback);
            Damage(trace.hitPlayer, player_id, amount, SourceOf(shooter.weapon), trace.headshot && def.headshotMultiplier > 1.0f);
        }
        return;
    }

    FVec3 velocity = direction * def.projectileSpeed;
    Float life = 4.0f;
    if (def.projectile == ProjectileKind::PEEL)
    {
        life = PEEL_FLIGHT;
        velocity = velocity + FVec3{0.0f, 5.0f, 0.0f};
        // Only so many peels per player: the oldest one is swept away.
        int count = 0;
        int oldest = -1;
        for (int i = 0; i < static_cast<int>(projectiles.size()); ++i)
        {
            if (projectiles[i].kind == ProjectileKind::PEEL && projectiles[i].owner == player_id)
            {
                ++count;
                if (oldest < 0 || projectiles[i].age > projectiles[oldest].age)
                {
                    oldest = i;
                }
            }
        }
        if (count >= MAX_PEELS && oldest >= 0)
        {
            projectiles.erase(projectiles.begin() + oldest);
        }
    }
    else if (def.projectile == ProjectileKind::GRAV)
    {
        life = GRAV_LIFETIME;
    }
    else if (def.projectile == ProjectileKind::CHICKEN)
    {
        life = CHICKEN_LIFETIME;
        velocity = velocity + FVec3{0.0f, 3.0f, 0.0f};
    }
    else if (def.projectile == ProjectileKind::SINGULARITY)
    {
        velocity = velocity + FVec3{0.0f, 5.0f, 0.0f};
    }
    else if (def.projectile == ProjectileKind::BOWLING)
    {
        life = BOWLING_LIFETIME;
        velocity = velocity + FVec3{0.0f, 1.5f, 0.0f};
    }
    else if (def.projectile == ProjectileKind::BEE)
    {
        // A whole swarm, scattered around the aim.
        for (int bee = 0; bee < BEES_PER_SHOT; ++bee)
        {
            const FVec3 scatter = PelletDirection(direction, pellet_seed + 101U, bee + 1, 0.3f);
            const FVec3 jitter{random.NextRange(-1.0f, 1.0f), random.NextRange(-0.5f, 1.0f), random.NextRange(-1.0f, 1.0f)};
            SpawnProjectile(player_id, ProjectileKind::BEE, origin + direction * 0.6f,
                            scatter * (def.projectileSpeed * random.NextRange(0.8f, 1.2f)) + jitter, BEE_LIFETIME);
        }
        shot.p1 = origin + direction;
        EmitEvent(shot);
        return;
    }
    else if (def.projectile == ProjectileKind::BUDDY)
    {
        life = BUDDY_LIFETIME;
        velocity = velocity + FVec3{0.0f, 4.0f, 0.0f};
    }
    else if (def.projectile == ProjectileKind::JELLY)
    {
        life = 10.0f;
        velocity = velocity + FVec3{0.0f, 5.0f, 0.0f};
    }
    else if (def.projectile == ProjectileKind::CRICKET)
    {
        life = CRICKET_LIFETIME;
        // Remote players kick themselves back as they fire, so only push the others here.
        if (shooter.control != PlayerControl::REMOTE)
        {
            ApplyImpulse(player_id, CricketRecoil(direction));
        }
    }
    SpawnProjectile(player_id, def.projectile, origin + direction * 0.5f, velocity, life);
    shot.p1 = origin + direction;
    EmitEvent(shot);
}

UInt16 World::SpawnProjectile(
    const int owner, const ProjectileKind kind, const FVec3 &position, const FVec3 &velocity,
    const Float life
)
{
    Projectile projectile;
    projectile.id = nextProjectileId++;
    if (nextProjectileId == 0)
    {
        nextProjectileId = 1;
    }
    projectile.owner = static_cast<UInt8>(owner);
    projectile.kind = kind;
    projectile.position = position;
    projectile.velocity = velocity;
    projectile.life = life;
    projectiles.push_back(projectile);
    return projectile.id;
}

Bool World::CanThrow(const Player &player, const Bool mine) const
{
    return player.alive && !Helpless(player) && player.chickenTimer <= 0.0f && player.throwCooldown <= 0.0f &&
           player.power != PowerKind::MAW && !player.infected &&
           match.phase == MatchPhase::PLAYING &&
           (mine ? player.mines : player.grenades) > 0;
}

Bool World::HostThrow(const int player_id, const Bool mine, const FVec3 &origin, const FVec3 &direction)
{
    Player &player = players[player_id];
    if (!CanThrow(player, mine))
    {
        return false;
    }
    player.throwCooldown = THROW_COOLDOWN;
    FVec3 start = origin;
    // Keep the throw from starting inside a wall when standing right against one.
    RayHit wall;
    if (arena.RayCast(origin, direction, 0.6f, wall))
    {
        start = origin + direction * std::max(0.0f, wall.distance - 0.25f);
    }
    else
    {
        start = origin + direction * 0.5f;
    }
    FVec3 inherited = player.move.velocity * 0.5f;
    inherited.y = std::max(0.0f, inherited.y) * 0.5f;
    if (mine)
    {
        player.mines = static_cast<Int16>(player.mines - 1);
        // Only so many mines per player: the oldest one fizzles out.
        int count = 0;
        int oldest = -1;
        for (int i = 0; i < static_cast<int>(projectiles.size()); ++i)
        {
            if (projectiles[i].kind == ProjectileKind::MINE && projectiles[i].owner == player_id)
            {
                ++count;
                if (oldest < 0 || projectiles[i].age > projectiles[oldest].age)
                {
                    oldest = i;
                }
            }
        }
        if (count >= MAX_ACTIVE_MINES && oldest >= 0)
        {
            projectiles.erase(projectiles.begin() + oldest);
        }
        SpawnProjectile(player_id, ProjectileKind::MINE, start,
                        direction * 7.0f + FVec3{0.0f, 2.5f, 0.0f} + inherited, MINE_LIFETIME);
    }
    else
    {
        player.grenades = static_cast<Int16>(player.grenades - 1);
        SpawnProjectile(player_id, ProjectileKind::GRENADE, start,
                        direction * 19.0f + FVec3{0.0f, 4.5f, 0.0f} + inherited, GRENADE_FUSE);
    }
    GameEvent event;
    event.type = EventType::THROW;
    event.a = static_cast<UInt8>(player_id);
    event.b = mine ? 1 : 0;
    event.p0 = start;
    EmitEvent(event);
    return true;
}

void World::HostRespawn(const int player_id)
{
    Player &player = players[player_id];
    Float yaw = 0.0f;
    const FVec3 position = PickSpawn(player_id, yaw);
    player.move = MoveState{};
    player.move.position = position;
    player.move.onGround = true;
    player.yaw = yaw;
    player.pitch = 0.0f;
    player.renderPosition = position;
    player.renderYaw = yaw;
    player.health = START_HEALTH;
    player.armor = 0;
    player.alive = true;
    player.deadTime = 0.0f;
    player.wantsRespawn = false;
    player.weapon = WeaponId::RIFLE;
    player.hasWeapon = {};
    player.hasWeapon[static_cast<int>(WeaponId::RIFLE)] = true;
    player.ammo = {};
    player.ammo[static_cast<int>(WeaponId::RIFLE)] = WeaponMagazine(WeaponId::RIFLE);
    player.reloadTimer = 0.0f;
    // Every life starts with two random guns on top of the rifle, the first one in hand.
    for (int given = 0; given < 2;)
    {
        const auto weapon = static_cast<WeaponId>(random.NextInt(1, LOADOUT_WEAPONS - 1));
        const int index = static_cast<int>(weapon);
        if (player.hasWeapon[index])
        {
            continue;
        }
        player.hasWeapon[index] = true;
        player.ammo[index] = WeaponMagazine(weapon);
        if (given == 0)
        {
            player.weapon = weapon;
        }
        ++given;
    }
    player.grenades = 2;
    player.mines = 1;
    if (player.infected)
    {
        // Zombies come back with nothing but their teeth, and tougher.
        player.hasWeapon = {};
        player.ammo = {};
        player.grenades = 0;
        player.mines = 0;
        player.health = INFECTED_HEALTH;
    }
    player.throwCooldown = 0.5f;
    player.fireCooldown = 0.3f;
    player.danceTimer = 0.0f;
    player.danceBy = -1;
    player.lockTarget = -1;
    player.lockTime = 0.0f;
    player.burnTimer = 0.0f;
    player.floatTimer = 0.0f;
    player.slamming = false;
    player.shrinkTimer = 0.0f;
    player.freezeTimer = 0.0f;
    player.slipTimer = 0.0f;
    player.slowTimer = 0.0f;
    player.meleeCooldown = 0.0f;
    player.meleeTime = 10.0f;
    player.chickenTimer = 0.0f;
    player.rocketTimer = 0.0f;
    player.rocketBy = -1;
    player.finishTime = -1.0f;
    player.finishVictim = -1;
    player.finishBy = -1;
    player.chargeTimer = 0.0f;
    player.power = PowerKind::NONE;
    player.powerTimer = 0.0f;
    player.fallPeak = 0.0f;
    player.emote = Emote::NONE;
    player.emoteTime = 0.0f;
    player.spawnCount = static_cast<UInt8>(player.spawnCount + 1);
    player.brain.path.clear();
    player.brain.hasGoal = false;
    player.brain.target = -1;
    GameEvent event;
    event.type = EventType::SPAWN;
    event.a = static_cast<UInt8>(player_id);
    event.p0 = position;
    EmitEvent(event);
}

void World::RestartMatch()
{
    match.phase = MatchPhase::PLAYING;
    match.timeRemaining = InfectedMode() ? INFECTED_ROUND_SECONDS : settings.timeLimitSeconds;
    match.winner = -1;
    match.outbreakTimer = OUTBREAK_DELAY;
    for (Player &player : players)
    {
        player.infected = false;
    }
    projectiles.clear();
    for (Pickup &pickup : pickups)
    {
        pickup.available = true;
        pickup.respawnTimer = 0.0f;
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (!players[i].active)
        {
            continue;
        }
        players[i].frags = 0;
        players[i].deaths = 0;
        HostRespawn(i);
    }
    GameEvent event;
    event.type = EventType::MATCH_START;
    EmitEvent(event);
}

void World::EmitEvent(GameEvent event)
{
    event.sequence = nextEventSequence++;
    if (nextEventSequence == 0)
    {
        nextEventSequence = 1;
    }
    event.time = time;
    eventLog.push_back(event);
    newEvents.push_back(event);
}

std::vector<GameEvent> World::TakeNewEvents()
{
    std::vector<GameEvent> events;
    events.swap(newEvents);
    return events;
}

void World::StepPlayers(
    const Float delta_seconds, const MoveInput &local_input, const FireRequest &local_fire
)
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player &player = players[i];
        if (!player.active)
        {
            continue;
        }
        player.fireCooldown = std::max(0.0f, player.fireCooldown - delta_seconds);
        player.throwCooldown = std::max(0.0f, player.throwCooldown - delta_seconds);
        player.fireFlash = std::max(0.0f, player.fireFlash - delta_seconds);
        player.meleeCooldown = std::max(0.0f, player.meleeCooldown - delta_seconds);
        player.meleeTime += delta_seconds;

        if (!player.alive)
        {
            player.deadTime += delta_seconds;
            if (match.phase != MatchPhase::PLAYING)
            {
                continue;
            }
            // Zombies take a little longer to crawl back.
            const Float least = player.infected && InfectedMode() ? ZOMBIE_RESPAWN : 0.0f;
            const Bool requested = player.wantsRespawn && player.deadTime > std::max(1.0f, least);
            Bool respawn = false;
            switch (player.control)
            {
            case PlayerControl::LOCAL:
                respawn = requested || player.deadTime > 5.0f;
                break;
            case PlayerControl::BOT:
                respawn = player.deadTime > std::max(2.0f, least);
                break;
            case PlayerControl::REMOTE:
                respawn = requested || player.deadTime > 6.0f;
                break;
            default:
                break;
            }
            if (respawn)
            {
                HostRespawn(i);
            }
            continue;
        }

        // Mega Health wears off; a zombie's extra toughness doesn't.
        if (player.health > MAX_HEALTH && !player.infected)
        {
            player.healthDecayTimer += delta_seconds;
            while (player.healthDecayTimer >= 1.0f && player.health > MAX_HEALTH)
            {
                player.healthDecayTimer -= 1.0f;
                player.health = static_cast<Int16>(player.health - 1);
            }
        }
        else
        {
            player.healthDecayTimer = 0.0f;
        }

        const Bool dancing = Helpless(player);
        StepStatus(i, delta_seconds);
        if (!player.alive)
        {
            continue;
        }
        if (player.finishVictim >= 0)
        {
            StepFinisher(i, delta_seconds);
        }
        else if (player.finishBy >= 0 && (!players[player.finishBy].active || players[player.finishBy].finishVictim != i))
        {
            // Whoever started it is gone.
            EndFinisher(i);
        }
        StepPower(i, delta_seconds);
        if (player.chargeTimer > 0.0f && player.alive)
        {
            player.chargeTimer -= delta_seconds;
            if (player.chargeTimer <= 0.0f)
            {
                player.chargeTimer = 0.0f;
                ReleaseCharge(i);
            }
        }
        if (!player.alive)
        {
            continue;
        }
        if (player.emote != Emote::NONE)
        {
            player.emoteTime += delta_seconds;
            if (player.emoteTime >= EmoteDuration(player.emote))
            {
                player.emote = Emote::NONE;
            }
        }

        if (player.control == PlayerControl::LOCAL)
        {
            MoveEvents events;
            const MoveInput input = StatusMove(player, local_input);
            if (player.emote != Emote::NONE && (input.forward != 0.0f || input.right != 0.0f || input.jump ||
                                                input.dodge != DodgeDirection::NONE || local_fire.fire ||
                                                local_fire.throwGrenade || local_fire.placeMine || local_fire.melee))
            {
                HostEmote(i, Emote::NONE);
            }
            StepMovement(player.move, input, delta_seconds, arena, events);
            if (local_fire.melee)
            {
                HostMelee(i, local_fire.origin, local_fire.throwDirection);
            }
            localMoveEvents = events;
            if (local_fire.fire && CanFire(player))
            {
                ConsumeShot(player);
                HostFire(i, local_fire.origin, local_fire.direction, random.Next());
            }
            if (local_fire.throwGrenade || local_fire.placeMine)
            {
                HostThrow(i, local_fire.placeMine, local_fire.origin, local_fire.throwDirection);
            }
        }
        else if (player.control == PlayerControl::BOT)
        {
            MoveInput input;
            FireRequest fire;
            if (!botsPaused)
            {
                UpdateBot(*this, i, delta_seconds, input, fire);
            }
            if (dancing)
            {
                fire = FireRequest{};
            }
            player.sprintHeld = input.sprint && (input.forward != 0.0f || input.right != 0.0f);
            input = StatusMove(player, input);
            MoveEvents events;
            StepMovement(player.move, input, delta_seconds, arena, events);
            if (fire.melee)
            {
                HostMelee(i, fire.origin, fire.throwDirection);
            }
            if (fire.fire && CanFire(player))
            {
                ConsumeShot(player);
                const FVec3 direction = ApplySpread(player, fire.direction, random.Next());
                HostFire(i, fire.origin, direction, random.Next());
            }
            if (fire.throwGrenade || fire.placeMine)
            {
                HostThrow(i, fire.placeMine, fire.origin, fire.throwDirection);
            }
        }

        if (player.alive && player.move.position.y < -10.0f)
        {
            EndFinisher(i);
            Kill(i, i, SourceOf(player.weapon), false);
        }
        if (player.alive && player.danceTimer > 0.0f)
        {
            player.danceTimer -= delta_seconds;
            if (player.danceTimer <= 0.0f)
            {
                FinishDance(i);
            }
        }
    }
}

Bool World::CanEmote(const Player &player) const
{
    return player.alive && !Helpless(player) && player.floatTimer <= 0.0f && player.chickenTimer <= 0.0f &&
           match.phase == MatchPhase::PLAYING;
}

Bool World::Helpless(const Player &player)
{
    return player.danceTimer > 0.0f || player.freezeTimer > 0.0f || player.slipTimer > 0.0f ||
           player.rocketTimer > 0.0f || Finishing(player);
}

FVec3 World::PlayerEye(const Player &player)
{
    FVec3 eye = EyePosition(player.move);
    if (player.shrinkTimer > 0.0f)
    {
        eye.y = player.move.position.y + PLAYER_EYE_HEIGHT * SHRINK_SCALE;
    }
    else if (player.chickenTimer > 0.0f)
    {
        eye.y = player.move.position.y + 0.75f;
    }
    else if (player.power == PowerKind::TITAN)
    {
        // Not the full height: the titan still has to fit under the ceilings it walks beneath.
        eye.y = player.move.position.y + PLAYER_EYE_HEIGHT * 1.6f;
    }
    return eye;
}

primitive::AxisAlignedBox World::HitBounds(const Player &player)
{
    Float scale = 1.0f;
    if (player.shrinkTimer > 0.0f)
    {
        scale = SHRINK_SCALE;
    }
    else if (player.chickenTimer > 0.0f)
    {
        scale = 0.55f;
    }
    else if (player.power == PowerKind::TITAN)
    {
        scale = TITAN_SCALE;
    }
    if (scale == 1.0f)
    {
        return PlayerBounds(player.move.position);
    }
    const FVec3 p = player.move.position;
    const Float half = PLAYER_HALF_WIDTH * scale;
    return {{p.x - half, p.y, p.z - half}, {p.x + half, p.y + PLAYER_HEIGHT * scale, p.z + half}};
}

Int16 WeaponMagazine(const WeaponId weapon)
{
    return MAGAZINES[static_cast<int>(weapon) % WEAPON_COUNT];
}

Float WeaponReloadTime(const WeaponId weapon)
{
    return RELOAD_TIMES[static_cast<int>(weapon) % WEAPON_COUNT];
}

Bool World::StartReload(Player &player)
{
    const int weapon = static_cast<int>(player.weapon);
    if (!player.alive || !player.hasWeapon[weapon] || player.reloadTimer > 0.0f ||
        player.ammo[weapon] >= WeaponMagazine(player.weapon))
    {
        return false;
    }
    player.reloadTimer = WeaponReloadTime(player.weapon);
    player.reloadWeapon = player.weapon;
    return true;
}

void World::StepStatusTimers(Player &player, const Float delta_seconds)
{
    // Reloading: switching away cancels it; an empty gun starts reloading by itself.
    if (player.reloadTimer > 0.0f)
    {
        if (!player.alive || player.weapon != player.reloadWeapon)
        {
            player.reloadTimer = 0.0f;
        }
        else
        {
            player.reloadTimer -= delta_seconds;
            if (player.reloadTimer <= 0.0f)
            {
                player.reloadTimer = 0.0f;
                player.ammo[static_cast<int>(player.reloadWeapon)] = WeaponMagazine(player.reloadWeapon);
            }
        }
    }
    else if (player.alive && player.hasWeapon[static_cast<int>(player.weapon)] &&
             player.ammo[static_cast<int>(player.weapon)] <= 0)
    {
        StartReload(player);
    }
    // Maw stamina: drains while sprinting, refills otherwise; running dry means a breather.
    if (player.power == PowerKind::MAW && player.sprintHeld && !player.exhausted)
    {
        player.stamina = std::max(0.0f, player.stamina - MAW_STAMINA_DRAIN * delta_seconds);
        player.exhausted = player.stamina <= 0.0f;
    }
    else
    {
        player.stamina = std::min(1.0f, player.stamina + MAW_STAMINA_REGEN * delta_seconds);
        if (player.stamina >= MAW_STAMINA_RESTART)
        {
            player.exhausted = false;
        }
    }
    player.shrinkTimer = std::max(0.0f, player.shrinkTimer - delta_seconds);
    player.freezeTimer = std::max(0.0f, player.freezeTimer - delta_seconds);
    player.slipTimer = std::max(0.0f, player.slipTimer - delta_seconds);
    player.slowTimer = std::max(0.0f, player.slowTimer - delta_seconds);
    player.chickenTimer = std::max(0.0f, player.chickenTimer - delta_seconds);
    player.powerTimer = std::max(0.0f, player.powerTimer - delta_seconds);
    if (player.powerTimer <= 0.0f)
    {
        player.power = PowerKind::NONE;
    }
}

MoveInput World::StatusMove(const Player &player, const MoveInput &input) const
{
    MoveInput result = input;
    if (Helpless(player))
    {
        result = MoveInput{};
        result.yaw = input.yaw;
    }
    if (player.slipTimer > 0.0f)
    {
        // Skidding on your back: no grip at all.
        result.friction = 0.06f;
    }
    if (player.infected)
    {
        result.speedScale *= INFECTED_SPEED;
    }
    if (player.slowTimer > 0.0f)
    {
        // Wading through zombie vomit.
        result.speedScale *= 0.55f;
        result.jump = false;
        result.dodge = DodgeDirection::NONE;
    }
    if (player.floatTimer > 0.0f)
    {
        // Drifting helplessly up: a little steering, no jumping or dodging.
        result.forward *= 0.25f;
        result.right *= 0.25f;
        result.jump = false;
        result.dodge = DodgeDirection::NONE;
        result.allowWallRun = false;
        result.gravityScale = -0.3f;
        result.maxRise = FLOAT_RISE;
    }
    if (player.rocketTimer > 0.0f)
    {
        // Blasting off: straight up and faster all the time, corkscrewing a little like a real rocket.
        const Float t = RocketAge(player);
        result.allowWallRun = false;
        result.gravityScale = -2.5f;
        result.maxRise = ROCKET_RISE;
        result.friction = 0.0f;
        result.push = result.push + FVec3{std::sin(t * 11.0f), 0.0f, std::cos(t * 11.0f)} * 9.0f;
    }
    // Black holes pull everyone in reach towards their core, lifting them off their feet.
    const FVec3 center = player.move.position + FVec3{0.0f, 0.9f, 0.0f};
    for (const Projectile &projectile : projectiles)
    {
        if (projectile.kind != ProjectileKind::SINGULARITY || !projectile.resting)
        {
            continue;
        }
        const FVec3 to = projectile.position - center;
        const Float distance = math::GetLength(to);
        if (distance > SINGULARITY_RADIUS || distance < 0.3f)
        {
            continue;
        }
        const Float strength = 1.0f - distance / SINGULARITY_RADIUS;
        const FVec3 direction = to * (1.0f / distance);
        result.push = result.push + direction * (14.0f + 38.0f * strength) +
                      FVec3{0.0f, PLAYER_GRAVITY * 0.9f * std::min(1.0f, strength * 2.0f), 0.0f};
        result.jump = false;
        result.dodge = DodgeDirection::NONE;
    }
    if (player.chickenTimer > 0.0f)
    {
        // Panicked flapping: quick, but no dodging or wall running.
        result.speedScale *= 1.1f;
        result.dodge = DodgeDirection::NONE;
        result.allowWallRun = false;
    }
    switch (player.power)
    {
    case PowerKind::RAMPAGE:
        result.speedScale *= 2.0f;
        break;
    case PowerKind::TITAN:
        result.speedScale *= 1.3f;
        break;
    case PowerKind::MAW:
        // A big fast serpent: no dodging or wall running. Sprinting burns stamina.
        result.speedScale *= 1.35f;
        if (player.sprintHeld && !player.exhausted && player.stamina > 0.0f)
        {
            result.speedScale *= MAW_SPRINT_SPEEDUP;
        }
        result.dodge = DodgeDirection::NONE;
        result.allowWallRun = false;
        break;
    case PowerKind::METEOR:
        // Moon jumps: floaty on the way up, normal on the way down so the landing hits hard.
        if (player.move.velocity.y > 0.0f)
        {
            result.gravityScale *= 0.35f;
        }
        break;
    default:
        break;
    }
    // Gluttons drag everyone nearby towards their mouth.
    for (const Player &glutton : players)
    {
        if (&glutton == &player || !glutton.active || !glutton.alive || glutton.power != PowerKind::GLUTTON)
        {
            continue;
        }
        const FVec3 to = glutton.move.position - player.move.position;
        const Float distance = math::GetLength(to);
        if (distance > GLUTTON_RADIUS || distance < 0.2f)
        {
            continue;
        }
        const Float strength = 1.0f - distance / GLUTTON_RADIUS;
        result.push = result.push + to * ((24.0f + 56.0f * strength) / distance);
        result.dodge = DodgeDirection::NONE;
    }
    return result;
}

void World::StartStatus(const int victim, const int attacker, const StatusKind kind)
{
    Player &player = players[victim];
    if (!player.active || !player.alive || Untouchable(player))
    {
        return;
    }
    switch (kind)
    {
    case StatusKind::FLOAT:
        player.floatTimer = FLOAT_SECONDS;
        player.floatBy = static_cast<Int16>(attacker);
        player.slamming = false;
        break;
    case StatusKind::SHRINK:
        player.shrinkTimer = SHRINK_SECONDS;
        break;
    case StatusKind::FREEZE:
        player.freezeTimer = FREEZE_SECONDS;
        player.emote = Emote::NONE;
        break;
    case StatusKind::SLAM:
        break;
    case StatusKind::CHICKEN:
        player.chickenTimer = CHICKEN_SECONDS;
        player.emote = Emote::NONE;
        player.lockTarget = -1;
        break;
    case StatusKind::ROCKET:
        // Nothing else matters now: whatever was going on, they're a firework.
        player.rocketTimer = ROCKET_SECONDS;
        player.rocketBy = static_cast<Int8>(attacker);
        player.emote = Emote::NONE;
        player.lockTarget = -1;
        player.floatTimer = 0.0f;
        player.slamming = false;
        player.chickenTimer = 0.0f;
        break;
    }
    if (attacker >= 0 && attacker != victim)
    {
        player.lastDamageFrom = static_cast<Int16>(attacker);
        player.lastDamageTime = time;
    }
    GameEvent event;
    event.type = EventType::STATUS;
    event.a = static_cast<UInt8>(victim);
    event.b = ToEventPlayer(attacker);
    event.c = static_cast<UInt8>(kind);
    event.p0 = player.move.position;
    EmitEvent(event);
}

void World::Warp(const int player_id, const FVec3 &position, const FVec3 &velocity)
{
    Player &player = players[player_id];
    player.move.position = position;
    player.move.velocity = velocity;
    player.move.onGround = false;
    player.renderPosition = position;
    player.warpCount = static_cast<UInt8>(player.warpCount + 1);
    player.brain.path.clear();
    player.brain.hasGoal = false;
}

void World::StepStatus(const int player_id, const Float delta_seconds)
{
    Player &player = players[player_id];
    StepStatusTimers(player, delta_seconds);

    // Rectified: the fuse burns down, they fly, and then they burst. Hitting a ceiling sets them off early.
    if (player.rocketTimer > 0.0f)
    {
        player.rocketTimer -= delta_seconds;
        RayHit ceiling;
        const Bool blocked =
            RocketAge(player) > 0.25f &&
            arena.RayCast(player.move.position + FVec3{0.0f, PLAYER_HEIGHT - 0.1f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.5f,
                          ceiling);
        if (player.rocketTimer <= 0.0f || blocked)
        {
            FinishRocket(player_id);
            return;
        }
    }

    // Skidding on a peel bowls over whoever you slide into: dominoes.
    if (player.slipTimer > 0.3f && LengthXZ(player.move.velocity) > 5.0f)
    {
        const FVec3 heading = math::GetNormalized(FVec3{player.move.velocity.x, 0.0f, player.move.velocity.z});
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            const Player &other = players[i];
            if (i == player_id || !other.active || !other.alive || other.slipTimer > 0.0f)
            {
                continue;
            }
            const FVec3 offset = other.move.position - player.move.position;
            if (LengthXZ(offset) < 1.2f && std::fabs(offset.y) < 1.2f)
            {
                Slip(i, player.slipBy >= 0 ? player.slipBy : player_id, heading);
            }
        }
    }

    // Floating ends in a slam back down; the landing hurts by how far it fell.
    if (player.floatTimer > 0.0f)
    {
        player.floatTimer -= delta_seconds;
        if (player.floatTimer <= 0.0f)
        {
            player.floatTimer = 0.0f;
            player.slamming = true;
            player.slamFrom = player.move.position.y;
            // Remote players slam themselves when the event reaches them.
            if (player.control != PlayerControl::REMOTE)
            {
                player.move.velocity.y = -SLAM_SPEED;
                player.move.onGround = false;
            }
            GameEvent event;
            event.type = EventType::STATUS;
            event.a = static_cast<UInt8>(player_id);
            event.b = ToEventPlayer(player.floatBy);
            event.c = static_cast<UInt8>(StatusKind::SLAM);
            event.p0 = player.move.position;
            EmitEvent(event);
        }
    }
    else if (player.slamming && (player.move.onGround || player.move.position.y < player.slamFrom - 40.0f))
    {
        player.slamming = false;
        const Float drop = player.slamFrom - player.move.position.y;
        if (drop > 1.0f)
        {
            const int attacker = player.floatBy >= 0 && players[player.floatBy].active ? player.floatBy : -1;
            const auto amount = static_cast<Int16>(std::min(150.0f, 10.0f + drop * 7.5f));
            Damage(player_id, attacker, amount, DamageSource::GRAV, false);
            GameEvent event;
            event.type = EventType::EXPLOSION;
            event.a = ToEventPlayer(attacker);
            event.b = static_cast<UInt8>(ProjectileKind::GRAV);
            event.c = 1;
            event.p0 = player.move.position;
            EmitEvent(event);
            if (!player.alive)
            {
                return;
            }
        }
    }

    // Black hole cores grind up whoever gets sucked in.
    player.coreTick = std::max(0.0f, player.coreTick - delta_seconds);
    if (player.coreTick <= 0.0f)
    {
        const FVec3 center = player.move.position + FVec3{0.0f, 0.9f, 0.0f};
        for (const Projectile &projectile : projectiles)
        {
            if (projectile.kind == ProjectileKind::SINGULARITY && projectile.resting &&
                math::GetLength(projectile.position - center) < CORE_RADIUS)
            {
                player.coreTick = CORE_TICK;
                Damage(player_id, projectile.owner, CORE_DAMAGE, DamageSource::SINGULARITY, false);
                if (!player.alive)
                {
                    return;
                }
                break;
            }
        }
    }

    // Shrunk players get squashed by anyone full-sized landing on or walking over them.
    if (player.shrinkTimer > 0.0f)
    {
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            const Player &other = players[i];
            if (i == player_id || !other.active || !other.alive || other.shrinkTimer > 0.0f)
            {
                continue;
            }
            const FVec3 offset = other.move.position - player.move.position;
            const Float rise = offset.y;
            if (LengthXZ(offset) < 0.75f && rise > -0.3f && rise < 1.1f && other.move.velocity.y <= 0.5f)
            {
                Kill(player_id, i, DamageSource::SQUASH, false);
                return;
            }
        }
    }
}

Bool World::CanMelee(const Player &player) const
{
    return player.alive && !Helpless(player) && player.chickenTimer <= 0.0f && player.meleeCooldown <= 0.0f &&
           player.power != PowerKind::MAW && !player.infected &&
           match.phase == MatchPhase::PLAYING;
}

int World::MeleeTarget(const int attacker, const FVec3 &origin, const FVec3 &direction, const Float range) const
{
    int best = -1;
    Float best_distance = range;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (i == attacker || !player.active || !player.alive || Finishing(player) || player.rocketTimer > 0.0f)
        {
            continue;
        }
        const primitive::AxisAlignedBox bounds = HitBounds(player);
        const FVec3 closest{math::Clamp(origin.x, bounds.min.x, bounds.max.x),
                            math::Clamp(origin.y, bounds.min.y, bounds.max.y),
                            math::Clamp(origin.z, bounds.min.z, bounds.max.z)};
        const FVec3 to = closest - origin;
        const Float distance = math::GetLength(to);
        if (distance >= best_distance)
        {
            continue;
        }
        // In front of the swing: a wide arc up close.
        if (distance > 0.4f && math::GetDotProduct(to * (1.0f / distance), direction) < 0.45f)
        {
            continue;
        }
        if (!arena.HasLineOfSight(origin, (bounds.min + bounds.max) * 0.5f))
        {
            continue;
        }
        best = i;
        best_distance = distance;
    }
    return best;
}

Bool World::HostMelee(const int player_id, const FVec3 &origin, const FVec3 &direction)
{
    Player &player = players[player_id];
    if (!CanMelee(player))
    {
        return false;
    }
    player.meleeCooldown = MELEE_COOLDOWN;
    player.meleeTime = 0.0f;
    player.emote = Emote::NONE;
    // Lunge into the swing; remote players lunge on their own machine.
    if (player.control != PlayerControl::REMOTE)
    {
        FVec3 lunge = direction;
        lunge.y = 0.0f;
        const Float length = math::GetLength(lunge);
        if (length > 0.1f)
        {
            player.move.velocity = player.move.velocity + lunge * (MELEE_LUNGE / length);
        }
    }
    GameEvent event;
    event.type = EventType::MELEE;
    event.a = static_cast<UInt8>(player_id);
    event.p0 = origin;
    event.p1 = direction;
    EmitEvent(event);
    const int target = MeleeTarget(player_id, origin, direction);
    if (target >= 0 && !SameTeam(player_id, target))
    {
        StartFinisher(player_id, target);
    }
    else
    {
        // The blade cuts monsters too (and takes a chunk out of the Maw).
        const TraceResult slash = Trace(origin, math::GetNormalized(direction), MELEE_RANGE + 0.5f, player_id);
        if (slash.hitMonster >= 0)
        {
            DamageMonster(static_cast<size_t>(slash.hitMonster), player_id, slash.hitMonster >= MAW_TARGET ? 250 : 400);
        }
    }
    return true;
}

void World::SteerChicken(Projectile &projectile, const Float delta_seconds) const
{
    const Float speed = math::GetLength(projectile.velocity);
    if (speed < 0.1f)
    {
        return;
    }
    const FVec3 heading = projectile.velocity * (1.0f / speed);
    int best = -1;
    Float best_score = 1e9f;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (i == projectile.owner || !player.active || !player.alive)
        {
            continue;
        }
        const FVec3 to = player.move.position + FVec3{0.0f, 0.8f, 0.0f} - projectile.position;
        const Float distance = math::GetLength(to);
        if (distance > CHICKEN_SIGHT || distance < 0.01f)
        {
            continue;
        }
        const Float facing = math::GetDotProduct(to * (1.0f / distance), heading);
        if (facing < 0.0f || !arena.HasLineOfSight(projectile.position, player.move.position + FVec3{0.0f, 0.8f, 0.0f}))
        {
            continue;
        }
        const Float score = distance * (2.0f - facing);
        if (score < best_score)
        {
            best_score = score;
            best = i;
        }
    }
    FVec3 wanted = heading;
    if (best >= 0)
    {
        wanted = math::GetNormalized(players[best].move.position + FVec3{0.0f, 0.8f, 0.0f} - projectile.position);
    }
    // Turn towards the prey at a limited rate, with a bit of flapping wobble (bees zigzag).
    const Bool bee = projectile.kind == ProjectileKind::BEE;
    const Float turn = std::min(1.0f, (bee ? BEE_TURN_RATE : CHICKEN_TURN_RATE) * delta_seconds);
    FVec3 direction = math::GetNormalized(heading + (wanted - heading) * turn);
    const Float wobble = projectile.age * (bee ? 23.0f : 9.0f) + static_cast<Float>(projectile.id);
    direction.y += std::sin(wobble) * (bee ? 2.5f : 0.6f) * delta_seconds;
    if (bee)
    {
        direction = direction + RightXZ(std::atan2(direction.x, direction.z)) * (std::cos(wobble * 1.3f) * 2.5f * delta_seconds);
    }
    projectile.velocity = math::GetNormalized(direction) * speed;
}

int World::DubstepTarget(const int shooter, const FVec3 &origin, const FVec3 &direction) const
{
    // Generous: anyone whose chest is within a narrow cone (or a body width of the beam) counts,
    // closest to the beam first.
    int best = -1;
    Float best_miss = 1e9f;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (i == shooter || !player.active || !player.alive || player.danceTimer > 0.0f)
        {
            continue;
        }
        const FVec3 chest = player.move.position + FVec3{0.0f, 1.0f, 0.0f};
        const FVec3 to = chest - origin;
        const Float along = math::GetDotProduct(to, direction);
        if (along < 0.5f || along > DUBSTEP_RANGE)
        {
            continue;
        }
        const Float miss = math::GetLength(to - direction * along);
        // A fat beam: easy to keep on someone.
        const Float allowed = std::max(1.8f, along * 0.16f);
        if (miss > allowed || miss / allowed >= best_miss || !arena.HasLineOfSight(origin, chest))
        {
            continue;
        }
        best_miss = miss / allowed;
        best = i;
    }
    return best;
}

Bool World::AdvanceLock(Player &player, const int target) const
{
    const Bool continued = target >= 0 && target == player.lockTarget && time - player.lockLast < DUBSTEP_LOCK_GAP;
    player.lockTime = continued ? player.lockTime + (time - player.lockLast) : 0.0f;
    player.lockTarget = static_cast<Int16>(target);
    player.lockLast = time;
    if (target >= 0 && player.lockTime >= DUBSTEP_LOCK_SECONDS)
    {
        player.lockTarget = -1;
        player.lockTime = 0.0f;
        return true;
    }
    return false;
}

void World::HostEmote(const int player_id, const Emote emote)
{
    Player &player = players[player_id];
    if (emote == Emote::NONE)
    {
        player.emote = Emote::NONE;
        return;
    }
    if (!CanEmote(player) || emote >= Emote::COUNT)
    {
        return;
    }
    player.emote = emote;
    player.emoteTime = 0.0f;
    GameEvent event;
    event.type = EventType::EMOTE;
    event.a = static_cast<UInt8>(player_id);
    event.b = static_cast<UInt8>(emote);
    event.p0 = player.move.position;
    EmitEvent(event);
}

void World::StartDance(const int victim, const int attacker)
{
    Player &player = players[victim];
    if (!player.active || !player.alive || player.danceTimer > 0.0f)
    {
        return;
    }
    player.danceTimer = DANCE_SECONDS;
    player.danceBy = static_cast<Int16>(attacker);
    player.emote = Emote::NONE;
    player.lastDamageFrom = static_cast<Int16>(attacker);
    player.lastDamageTime = time;
    GameEvent event;
    event.type = EventType::DANCE;
    event.a = static_cast<UInt8>(victim);
    event.b = ToEventPlayer(attacker);
    event.p0 = player.move.position;
    EmitEvent(event);
}

void World::FinishDance(const int dancer)
{
    Player &player = players[dancer];
    int attacker = player.danceBy;
    if (attacker < 0 || attacker >= MAX_PLAYERS || !players[attacker].active)
    {
        attacker = dancer;
    }
    const FVec3 position = player.move.position + FVec3{0.0f, 0.9f, 0.0f};
    player.danceTimer = 0.0f;
    Kill(dancer, attacker, DamageSource::DUBSTEP, false);
    Projectile blast;
    blast.owner = static_cast<UInt8>(attacker);
    blast.kind = ProjectileKind::BASS;
    blast.id = 0;
    Explode(blast, position);
}

void World::StartFinisher(const int attacker, const int victim)
{
    Player &a = players[attacker];
    Player &v = players[victim];
    const auto kind = FinisherFromIndex(a.finisher);
    // The victim is pulled into place in front of the attacker (or, for the Rectifier, with their
    // back to them), unless there's a wall in the way.
    FVec3 forward = v.move.position - a.move.position;
    forward.y = 0.0f;
    forward = math::GetLength(forward) > 0.05f ? math::GetNormalized(forward)
                                               : math::GetDirectionFromYawPitch(a.yaw, 0.0f);
    const Float gap = kind == FinisherId::SABER ? 1.5f : kind == FinisherId::PUMP ? 1.35f : 0.95f;
    const FVec3 spot = FVec3{a.move.position.x, v.move.position.y, a.move.position.z} + forward * gap;
    const FVec3 lift{0.0f, 1.0f, 0.0f};
    if (std::fabs(v.move.position.y - a.move.position.y) < 1.0f && arena.HasLineOfSight(a.move.position + lift, spot + lift))
    {
        Warp(victim, spot, FVec3{});
    }
    for (Player *player : {&a, &v})
    {
        player->finishTime = 0.0f;
        player->finishKind = static_cast<UInt8>(kind);
        player->emote = Emote::NONE;
        player->reloadTimer = 0.0f;
        player->chargeTimer = 0.0f;
        player->move.velocity.x = 0.0f;
        player->move.velocity.z = 0.0f;
    }
    a.finishVictim = static_cast<Int8>(victim);
    a.meleeTime = 10.0f;
    v.finishBy = static_cast<Int8>(attacker);
    v.lockTarget = -1;
    v.danceTimer = 0.0f;
    v.floatTimer = 0.0f;
    v.slamming = false;
    v.freezeTimer = 0.0f;
    v.slipTimer = 0.0f;
    v.chickenTimer = 0.0f;
    v.lastDamageFrom = static_cast<Int16>(attacker);
    v.lastDamageTime = time;
    GameEvent event;
    event.type = EventType::FINISH;
    event.a = static_cast<UInt8>(attacker);
    event.b = static_cast<UInt8>(victim);
    event.c = static_cast<UInt8>(kind);
    event.p0 = a.move.position;
    event.p1 = v.move.position;
    EmitEvent(event);
}

void World::EndFinisher(const int player_id)
{
    if (player_id < 0 || player_id >= MAX_PLAYERS || !Finishing(players[player_id]))
    {
        return;
    }
    Player &player = players[player_id];
    const int other = player.finishVictim >= 0 ? player.finishVictim : player.finishBy;
    for (const int id : {player_id, other})
    {
        if (id >= 0 && id < MAX_PLAYERS)
        {
            players[id].finishTime = -1.0f;
            players[id].finishVictim = -1;
            players[id].finishBy = -1;
        }
    }
    GameEvent event;
    event.type = EventType::FINISH;
    event.a = static_cast<UInt8>(player_id);
    event.b = 255;
    EmitEvent(event);
}

void World::StepFinisher(const int attacker, const Float delta_seconds)
{
    Player &a = players[attacker];
    const int victim = a.finishVictim;
    if (victim < 0 || victim >= MAX_PLAYERS || !players[victim].active || !players[victim].alive ||
        players[victim].finishBy != attacker)
    {
        EndFinisher(attacker);
        return;
    }
    Player &v = players[victim];
    a.finishTime += delta_seconds;
    v.finishTime = a.finishTime;
    const auto kind = FinisherFromIndex(a.finishKind);
    if (a.finishTime < FinisherSeconds(kind))
    {
        return;
    }
    // The end: both are let go, and the victim gets what's coming.
    a.finishTime = v.finishTime = -1.0f;
    a.finishVictim = -1;
    v.finishBy = -1;
    // The attacker's bit of breathing room before swinging again.
    a.meleeCooldown = std::max(a.meleeCooldown, 0.3f);
    switch (kind)
    {
    case FinisherId::RECTIFIER:
        StartStatus(victim, attacker, StatusKind::ROCKET);
        break;
    case FinisherId::PUMP:
        Kill(victim, attacker, DamageSource::PUMP, false);
        break;
    default:
        Kill(victim, attacker, DamageSource::MELEE, false);
        break;
    }
}

void World::FinishRocket(const int victim)
{
    Player &player = players[victim];
    int attacker = player.rocketBy;
    if (attacker < 0 || attacker >= MAX_PLAYERS || !players[attacker].active)
    {
        attacker = victim;
    }
    player.rocketTimer = 0.0f;
    player.rocketBy = -1;
    // Clients burst the fireworks when they see the kill (DamageSource::RECTIFIER).
    Kill(victim, attacker, DamageSource::RECTIFIER, false);
}

void World::StepProjectiles(const Float delta_seconds)
{
    std::vector<Projectile> survivors;
    survivors.reserve(projectiles.size());
    // Explosions can set off other explosives, so blasts are collected and applied after the
    // loop over a stable list.
    std::vector<std::pair<Projectile, FVec3>> blasts;
    // Monster id, attacker, damage.
    // Monster id (or MAW_TARGET plus a hazard index), attacker, damage.
    std::vector<std::tuple<int, UInt8, Int16>> monster_damage;
    for (Projectile projectile : projectiles)
    {
        projectile.life -= delta_seconds;
        projectile.age += delta_seconds;
        const ProjectileKind kind = projectile.kind;
        const Bool explosive = GetBlastDef(kind).radius > 0.0f;

        if (projectile.detonate)
        {
            blasts.emplace_back(projectile, projectile.position);
            continue;
        }

        if (kind == ProjectileKind::MINE && projectile.resting)
        {
            if (projectile.life <= 0.0f)
            {
                continue;
            }
            if (!projectile.armed && projectile.age >= MINE_ARM_SECONDS)
            {
                projectile.armed = true;
                GameEvent event;
                event.type = EventType::MINE_ARMED;
                event.a = projectile.owner;
                event.p0 = projectile.position;
                EmitEvent(event);
            }
            Bool triggered = false;
            for (int i = 0; projectile.armed && i < MAX_PLAYERS && !triggered; ++i)
            {
                const Player &player = players[i];
                if (!player.active || !player.alive || i == projectile.owner)
                {
                    continue;
                }
                const FVec3 center = player.move.position + FVec3{0.0f, 0.8f, 0.0f};
                triggered = math::GetLength(center - projectile.position) < MINE_TRIGGER_RADIUS &&
                            arena.HasLineOfSight(projectile.position + FVec3{0.0f, 0.3f, 0.0f}, center);
            }
            if (triggered)
            {
                blasts.emplace_back(projectile, projectile.position);
                continue;
            }
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::PEEL && projectile.resting)
        {
            if (projectile.life <= 0.0f)
            {
                continue;
            }
            int slipper = -1;
            for (int i = 0; projectile.age >= PEEL_ARM && i < MAX_PLAYERS && slipper < 0; ++i)
            {
                const Player &player = players[i];
                if (!player.active || !player.alive || player.slipTimer > 0.0f ||
                    (i == projectile.owner && projectile.age < PEEL_OWNER_SAFE))
                {
                    continue;
                }
                const FVec3 offset = player.move.position - projectile.position;
                if (LengthXZ(offset) < PEEL_TRIGGER && offset.y > -0.4f && offset.y < 0.7f)
                {
                    slipper = i;
                }
            }
            if (slipper >= 0)
            {
                // Skid on the way they were going (or facing, if they stood still).
                const Player &victim = players[slipper];
                FVec3 heading{victim.move.velocity.x, 0.0f, victim.move.velocity.z};
                if (LengthXZ(heading) < 2.0f)
                {
                    heading = FVec3{std::sin(victim.yaw), 0.0f, std::cos(victim.yaw)};
                }
                Slip(slipper, projectile.owner, math::GetNormalized(heading));
                continue;
            }
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::SINGULARITY && projectile.resting)
        {
            // An open black hole: collapses with a bang when its time is up.
            if (projectile.life <= 0.0f)
            {
                blasts.emplace_back(projectile, projectile.position);
                continue;
            }
            survivors.push_back(projectile);
            continue;
        }
        if (kind == ProjectileKind::CHICKEN || kind == ProjectileKind::BEE)
        {
            SteerChicken(projectile, delta_seconds);
        }
        const Bool falls = kind == ProjectileKind::GRENADE || kind == ProjectileKind::MINE ||
                           kind == ProjectileKind::SINGULARITY || kind == ProjectileKind::ANVIL ||
                           kind == ProjectileKind::BOWLING || kind == ProjectileKind::BUDDY ||
                           kind == ProjectileKind::JELLY || kind == ProjectileKind::PEEL || kind == ProjectileKind::VOMIT;
        if (projectile.resting)
        {
            if (projectile.life <= 0.0f)
            {
                blasts.emplace_back(projectile, projectile.position);
                continue;
            }
            survivors.push_back(projectile);
            continue;
        }
        if (falls)
        {
            // Anvils fall like, well, anvils.
            projectile.velocity.y -= GRAVITY * (kind == ProjectileKind::ANVIL ? 1.6f : 1.0f) * delta_seconds;
        }
        if (kind == ProjectileKind::ANVIL && projectile.target >= 0)
        {
            // Drift over the marked player's head, slower than they can run: keep moving to get away.
            const Player &mark = players[projectile.target];
            FVec3 drift{};
            if (mark.active && mark.alive)
            {
                drift = mark.move.position - projectile.position;
                drift.y = 0.0f;
                const Float length = LengthXZ(drift);
                drift = length > 0.05f ? drift * (std::min(ANVIL_DRIFT_SPEED, length * 8.0f) / length) : FVec3{};
            }
            projectile.velocity.x = drift.x;
            projectile.velocity.z = drift.z;
        }

        const FVec3 motion = projectile.velocity * delta_seconds;
        const Float distance = math::GetLength(motion);
        const FVec3 direction = motion * (distance > 0.0f ? 1.0f / distance : 0.0f);
        Float best = distance;
        Bool hit_arena = false;
        int hit_player = -1;
        Bool headshot = false;
        FVec3 normal{0.0f, 1.0f, 0.0f};
        RayHit arena_hit;
        if (distance > 0.0f && arena.RayCast(projectile.position, direction, distance, arena_hit))
        {
            best = arena_hit.distance;
            hit_arena = true;
            normal = arena_hit.normal;
        }
        // Mines in flight pass through players; a ricocheting disc can come back for its owner.
        const Bool hits_players = kind != ProjectileKind::MINE;
        for (int i = 0; hits_players && distance > 0.0f && i < MAX_PLAYERS; ++i)
        {
            const Player &player = players[i];
            const Bool owner_safe = kind != ProjectileKind::PEEL || projectile.bounces == 0;
            if (!player.active || !player.alive || (i == projectile.owner && owner_safe))
            {
                continue;
            }
            const primitive::AxisAlignedBox bounds = primitive::GetExpanded(
                HitBounds(player), FVec3{0.15f, 0.1f, 0.15f}
            );
            Float player_distance = 0.0f;
            FVec3 player_normal;
            if (primitive::IntersectRay(
                    bounds, projectile.position, direction, best, player_distance, player_normal
                ) &&
                player_distance <= best)
            {
                best = player_distance;
                hit_player = i;
                hit_arena = false;
                normal = player_normal;
                const Float hit_height = projectile.position.y + direction.y * player_distance - player.move.position.y;
                headshot = hit_height > PLAYER_HEAD_LINE;
            }
        }
        int hit_monster = -1;
        for (size_t m = 0; hits_players && distance > 0.0f && m < monsters.size(); ++m)
        {
            if (MonsterPresence(monsters[m]) < 0.5f)
            {
                continue;
            }
            Float monster_distance = 0.0f;
            FVec3 monster_normal;
            if (primitive::IntersectRay(primitive::GetExpanded(MonsterBounds(monsters[m]), FVec3{0.1f, 0.1f, 0.1f}),
                                        projectile.position, direction, best, monster_distance, monster_normal) &&
                monster_distance <= best)
            {
                best = monster_distance;
                hit_monster = static_cast<int>(m);
                hit_player = -1;
                hit_arena = false;
                normal = monster_normal;
            }
        }
        for (size_t h = 0; hits_players && distance > 0.0f && h < hazardStates.size() && h < arena.hazards.size(); ++h)
        {
            if (arena.hazards[h].kind != HazardKind::MAW || !MawShootable(hazardStates[h]))
            {
                continue;
            }
            Float maw_distance = 0.0f;
            FVec3 maw_normal;
            if (RayHitsMaw(hazardStates[h], projectile.position, direction, best, maw_distance, maw_normal) &&
                maw_distance <= best)
            {
                best = maw_distance;
                hit_monster = MAW_TARGET + static_cast<int>(h);
                hit_player = -1;
                hit_arena = false;
                normal = maw_normal;
            }
        }
        const FVec3 contact = projectile.position + direction * std::max(0.0f, best - 0.05f);
        // Monster hits are applied after the sweep, so the list stays put while it runs.
        const auto hurt_monster = [&](const Int16 amount)
        {
            monster_damage.emplace_back(hit_monster >= MAW_TARGET ? hit_monster
                                                                  : static_cast<int>(monsters[static_cast<size_t>(hit_monster)].id),
                                        projectile.owner, amount);
        };

        if (kind == ProjectileKind::BEE)
        {
            if (hit_player >= 0)
            {
                Damage(hit_player, projectile.owner, GetWeaponDef(WeaponId::BEES).damage, DamageSource::BEES, false);
                continue;
            }
            if (hit_monster >= 0)
            {
                hurt_monster(GetWeaponDef(WeaponId::BEES).damage);
                continue;
            }
            if (projectile.life <= 0.0f)
            {
                continue;
            }
            if (hit_arena)
            {
                // Bounce off and keep buzzing.
                projectile.velocity = projectile.velocity - normal * (2.0f * math::GetDotProduct(projectile.velocity, normal));
                projectile.position = contact + normal * 0.1f;
                survivors.push_back(projectile);
                continue;
            }
            projectile.position = projectile.position + motion;
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::ANVIL)
        {
            if (hit_player >= 0)
            {
                // Flattened.
                Kill(hit_player, projectile.owner == hit_player ? hit_player : projectile.owner, DamageSource::ANVIL, false);
                projectile.position = contact;
                survivors.push_back(projectile);
                continue;
            }
            if (hit_monster >= 0)
            {
                hurt_monster(500);
                blasts.emplace_back(projectile, contact);
                continue;
            }
            if (hit_arena || projectile.life <= 0.0f)
            {
                blasts.emplace_back(projectile, contact);
                continue;
            }
            projectile.position = projectile.position + motion;
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::BUDDY)
        {
            // A little walking bomb: lands, runs at the nearest enemy, lights its fuse up close.
            if (projectile.life <= 0.0f)
            {
                blasts.emplace_back(projectile, projectile.position + FVec3{0.0f, 0.5f, 0.0f});
                continue;
            }
            const int prey = NearestEnemy(projectile.position + FVec3{0.0f, 0.5f, 0.0f}, projectile.owner, 35.0f);
            const Bool close = prey >= 0 && math::GetLength(players[prey].move.position - projectile.position) < BUDDY_TRIGGER;
            if (!projectile.armed && (close || hit_player >= 0 || hit_monster >= 0))
            {
                projectile.armed = true;
                projectile.life = BUDDY_FUSE;
                GameEvent event;
                event.type = EventType::BOUNCE;
                event.b = static_cast<UInt8>(kind);
                event.c = 3;
                event.p0 = projectile.position;
                event.p1 = {0.0f, 1.0f, 0.0f};
                EmitEvent(event);
            }
            if (projectile.armed)
            {
                projectile.velocity.x = 0.0f;
                projectile.velocity.z = 0.0f;
            }
            else if (prey >= 0 && projectile.bounces > 0)
            {
                const FVec3 to = players[prey].move.position - projectile.position;
                const Float flat = LengthXZ(to);
                if (flat > 0.1f)
                {
                    projectile.velocity.x = to.x / flat * BUDDY_SPEED;
                    projectile.velocity.z = to.z / flat * BUDDY_SPEED;
                }
            }
            if (hit_arena)
            {
                if (normal.y > 0.7f)
                {
                    // On its feet.
                    projectile.velocity.y = 0.0f;
                    projectile.bounces = 1;
                }
                else
                {
                    // Bumped into a wall: turn away along it.
                    const Float into = math::GetDotProduct(projectile.velocity, normal);
                    projectile.velocity = projectile.velocity - normal * (2.0f * into);
                    projectile.velocity.y = std::min(projectile.velocity.y, 0.0f);
                }
                projectile.position = contact + normal * 0.05f;
                survivors.push_back(projectile);
                continue;
            }
            if (hit_player < 0 && hit_monster < 0)
            {
                projectile.position = projectile.position + motion;
            }
            if (projectile.position.y < -20.0f)
            {
                continue;
            }
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::JELLY)
        {
            // A jelly cube: every landing is a crushing shockwave, then it leaps at the next victim.
            if (projectile.life <= 0.0f || projectile.position.y < -20.0f)
            {
                continue;
            }
            const Bool landed = (hit_arena && normal.y > 0.7f) || hit_player >= 0 || hit_monster >= 0;
            if (landed)
            {
                blasts.emplace_back(projectile, contact + FVec3{0.0f, 0.4f, 0.0f});
                projectile.bounces = static_cast<UInt8>(projectile.bounces + 1);
                if (projectile.bounces >= JELLY_LANDINGS)
                {
                    continue;
                }
                projectile.position = contact + FVec3{0.0f, 0.15f, 0.0f};
                const int prey = NearestEnemy(contact + FVec3{0.0f, 1.0f, 0.0f}, projectile.owner, 25.0f);
                if (prey >= 0)
                {
                    const FVec3 to = players[prey].move.position - contact;
                    projectile.velocity = FVec3{to.x / JELLY_HOP_TIME,
                                                (to.y + 0.5f * GRAVITY * JELLY_HOP_TIME * JELLY_HOP_TIME) / JELLY_HOP_TIME,
                                                to.z / JELLY_HOP_TIME};
                }
                else
                {
                    projectile.velocity = FVec3{projectile.velocity.x * 0.4f, 9.0f, projectile.velocity.z * 0.4f};
                }
                survivors.push_back(projectile);
                continue;
            }
            if (hit_arena)
            {
                const Float into = math::GetDotProduct(projectile.velocity, normal);
                projectile.velocity = (projectile.velocity - normal * (1.6f * into)) * 0.7f;
                projectile.position = contact + normal * 0.05f;
                survivors.push_back(projectile);
                continue;
            }
            projectile.position = projectile.position + motion;
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::BOWLING)
        {
            const Float speed = math::GetLength(projectile.velocity);
            if (projectile.life <= 0.0f)
            {
                GameEvent event;
                event.type = EventType::BOUNCE;
                event.b = static_cast<UInt8>(kind);
                event.c = 1;
                event.p0 = projectile.position;
                event.p1 = {0.0f, 1.0f, 0.0f};
                EmitEvent(event);
                continue;
            }
            if ((hit_player >= 0 || hit_monster >= 0) && speed > BOWLING_KILL_SPEED)
            {
                // STRIKE: the ball ploughs on through.
                if (hit_player >= 0)
                {
                    const FVec3 fling = math::GetNormalized(FVec3{direction.x, 0.0f, direction.z} + FVec3{0.0f, 0.001f, 0.0f}) * 12.0f +
                                        FVec3{0.0f, 9.0f, 0.0f};
                    players[hit_player].move.velocity = players[hit_player].move.velocity + fling;
                    Kill(hit_player, projectile.owner, DamageSource::BOWLING, false);
                }
                else
                {
                    hurt_monster(300);
                }
                GameEvent event;
                event.type = EventType::BOUNCE;
                event.b = static_cast<UInt8>(kind);
                event.c = 2;
                event.p0 = contact;
                event.p1 = direction;
                EmitEvent(event);
                projectile.velocity = projectile.velocity * 0.85f;
                projectile.position = projectile.position + motion;
                survivors.push_back(projectile);
                continue;
            }
            if (hit_arena)
            {
                const Float into = math::GetDotProduct(projectile.velocity, normal);
                if (normal.y > 0.7f)
                {
                    // Rolling: lose the bounce, keep the roll.
                    projectile.velocity.y = std::max(0.0f, -into * 0.25f);
                    if (-into > 4.0f)
                    {
                        GameEvent event;
                        event.type = EventType::BOUNCE;
                        event.b = static_cast<UInt8>(kind);
                        event.p0 = contact;
                        event.p1 = normal;
                        EmitEvent(event);
                    }
                }
                else
                {
                    // Off the walls it rebounds.
                    projectile.velocity = (projectile.velocity - normal * (1.7f * into)) * 0.8f;
                }
                projectile.position = contact + normal * 0.05f;
                survivors.push_back(projectile);
                continue;
            }
            // Barely any rolling friction.
            projectile.velocity.x *= 1.0f - 0.08f * delta_seconds;
            projectile.velocity.z *= 1.0f - 0.08f * delta_seconds;
            projectile.position = projectile.position + motion;
            if (projectile.position.y < -20.0f)
            {
                continue;
            }
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::VOMIT)
        {
            const Bool hit = hit_arena || hit_player >= 0 || hit_monster >= 0;
            if (!hit && projectile.life > 0.0f)
            {
                projectile.position = projectile.position + motion;
                survivors.push_back(projectile);
                continue;
            }
            // Splat: every survivor in the puddle is slowed to a crawl.
            const FVec3 at = hit ? contact : projectile.position;
            for (int i = 0; i < MAX_PLAYERS; ++i)
            {
                Player &player = players[i];
                if (!player.active || !player.alive || player.infected)
                {
                    continue;
                }
                const FVec3 center = player.move.position + FVec3{0.0f, 0.9f, 0.0f};
                if (i == hit_player ||
                    (math::GetLength(center - at) < VOMIT_RADIUS &&
                     arena.HasLineOfSight(at + normal * 0.3f, center)))
                {
                    player.slowTimer = VOMIT_SLOW_SECONDS;
                }
            }
            GameEvent event;
            event.type = EventType::BOUNCE;
            event.b = static_cast<UInt8>(kind);
            event.c = 3;
            event.p0 = at;
            event.p1 = normal;
            EmitEvent(event);
            continue;
        }

        if (kind == ProjectileKind::PEEL)
        {
            // A lobbed banana peel: whoever it smacks into slips at once; on a floor it lies in wait.
            if (hit_monster >= 0)
            {
                hurt_monster(60);
                continue;
            }
            if (hit_player >= 0)
            {
                Slip(hit_player, projectile.owner, direction);
                continue;
            }
            if (projectile.life <= 0.0f)
            {
                continue;
            }
            if (hit_arena)
            {
                GameEvent event;
                event.type = EventType::BOUNCE;
                event.b = static_cast<UInt8>(kind);
                event.p0 = contact;
                event.p1 = normal;
                if (normal.y > 0.6f)
                {
                    projectile.position = contact + normal * 0.03f;
                    projectile.velocity = FVec3{};
                    projectile.resting = true;
                    projectile.age = 0.0f;
                    projectile.life = PEEL_LIFETIME;
                    event.c = 2;
                    EmitEvent(event);
                    survivors.push_back(projectile);
                    continue;
                }
                // Off a wall it flops back down.
                projectile.velocity = (projectile.velocity - normal * (2.0f * math::GetDotProduct(projectile.velocity, normal))) * 0.4f;
                projectile.position = contact + normal * 0.05f;
                EmitEvent(event);
                survivors.push_back(projectile);
                continue;
            }
            projectile.position = projectile.position + motion;
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::SINGULARITY)
        {
            if (hit_arena || hit_player >= 0 || hit_monster >= 0 || projectile.life <= 0.0f)
            {
                // Opens where it lands, hovering a little off the surface.
                projectile.position = (hit_arena || hit_player >= 0 || hit_monster >= 0 ? contact : projectile.position) +
                                      normal * 0.8f + FVec3{0.0f, 0.7f, 0.0f};
                RayHit ceiling;
                if (arena.RayCast(projectile.position, {0.0f, 1.0f, 0.0f}, 0.5f, ceiling))
                {
                    projectile.position.y -= 0.5f - ceiling.distance;
                }
                projectile.velocity = FVec3{};
                projectile.resting = true;
                projectile.armed = true;
                projectile.age = 0.0f;
                projectile.life = SINGULARITY_SECONDS;
                GameEvent event;
                event.type = EventType::BOUNCE;
                event.b = static_cast<UInt8>(kind);
                event.c = 1;
                event.p0 = projectile.position;
                event.p1 = normal;
                EmitEvent(event);
                survivors.push_back(projectile);
                continue;
            }
            projectile.position = projectile.position + motion;
            survivors.push_back(projectile);
            continue;
        }

        if (kind == ProjectileKind::NOVA || kind == ProjectileKind::CRICKET || kind == ProjectileKind::GRAV ||
            kind == ProjectileKind::CHICKEN)
        {
            if (hit_arena || hit_player >= 0 || hit_monster >= 0 || projectile.life <= 0.0f)
            {
                if (kind == ProjectileKind::CRICKET && hit_player >= 0)
                {
                    // A direct hit adds a shove along the shot on top of the blast.
                    ApplyImpulse(hit_player, direction * 14.0f);
                }
                blasts.emplace_back(projectile, hit_arena || hit_player >= 0 || hit_monster >= 0 ? contact : projectile.position);
                continue;
            }
            projectile.position = projectile.position + motion;
            survivors.push_back(projectile);
            continue;
        }

        if (explosive && kind != ProjectileKind::MINE && projectile.life <= 0.0f)
        {
            blasts.emplace_back(projectile, projectile.position);
            continue;
        }
        if (kind == ProjectileKind::MINE && projectile.life <= 0.0f)
        {
            continue;
        }

        if (hit_arena || hit_player >= 0)
        {
            if (kind == ProjectileKind::MINE)
            {
                // Mines stick to whatever they land on.
                projectile.position = contact + normal * 0.08f;
                projectile.velocity = FVec3{};
                projectile.resting = true;
                projectile.age = 0.0f;
                projectile.life = MINE_LIFETIME;
                GameEvent event;
                event.type = EventType::BOUNCE;
                event.b = static_cast<UInt8>(kind);
                event.p0 = projectile.position;
                event.p1 = normal;
                EmitEvent(event);
                survivors.push_back(projectile);
                continue;
            }
            const Float into = math::GetDotProduct(projectile.velocity, normal);
            const FVec3 reflected = projectile.velocity - normal * (1.6f * into);
            // Rolling friction along the surface.
            projectile.velocity = reflected * 0.72f;
            projectile.position = contact + normal * 0.06f;
            projectile.bounces = static_cast<UInt8>(std::min(255, projectile.bounces + 1));
            if (-into > 3.0f)
            {
                GameEvent event;
                event.type = EventType::BOUNCE;
                event.b = static_cast<UInt8>(kind);
                event.p0 = contact;
                event.p1 = normal;
                EmitEvent(event);
            }
            if (normal.y > 0.7f && math::GetLength(projectile.velocity) < 1.6f)
            {
                projectile.resting = true;
                projectile.velocity = FVec3{};
            }
            survivors.push_back(projectile);
            continue;
        }
        projectile.position = projectile.position + motion;
        if (projectile.position.y < -20.0f)
        {
            continue;
        }
        survivors.push_back(projectile);
    }
    projectiles.swap(survivors);

    for (const auto &[id, attacker, amount] : monster_damage)
    {
        if (id >= MAW_TARGET)
        {
            DamageMaw(static_cast<size_t>(id - MAW_TARGET), attacker < MAX_PLAYERS ? attacker : -1, amount);
            continue;
        }
        for (size_t m = 0; m < monsters.size(); ++m)
        {
            if (monsters[m].id == id)
            {
                DamageMonster(m, attacker < MAX_PLAYERS ? attacker : -1, amount);
                break;
            }
        }
    }
    for (const auto &[projectile, position] : blasts)
    {
        Explode(projectile, position);
    }
}

void World::Explode(const Projectile &projectile, const FVec3 &position)
{
    const BlastDef &def = GetBlastDef(projectile.kind);
    GameEvent event;
    event.type = EventType::EXPLOSION;
    event.a = projectile.owner;
    event.b = static_cast<UInt8>(projectile.kind);
    event.p0 = position;
    EmitEvent(event);

    // Monsters (Boomers, anvils, meteors) have no owner; their blasts count as hazards.
    const int owner = projectile.owner < MAX_PLAYERS && players[projectile.owner].active ? projectile.owner : -1;

    // Grenades and mines caught in the blast go off too (a moment later, on the next tick).
    for (Projectile &other : projectiles)
    {
        if (other.id == projectile.id || GetBlastDef(other.kind).radius <= 0.0f ||
            other.kind == ProjectileKind::NOVA || other.kind == ProjectileKind::CRICKET ||
            other.kind == ProjectileKind::GRAV || other.kind == ProjectileKind::CHICKEN ||
            other.kind == ProjectileKind::SINGULARITY || other.kind == ProjectileKind::ANVIL ||
            other.kind == ProjectileKind::JELLY)
        {
            continue;
        }
        if (math::GetLength(other.position - position) < def.radius * 0.8f &&
            arena.HasLineOfSight(position, other.position + FVec3{0.0f, 0.2f, 0.0f}))
        {
            other.detonate = true;
        }
    }

    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (!player.active || !player.alive)
        {
            continue;
        }
        const primitive::AxisAlignedBox bounds = HitBounds(player);
        const FVec3 closest{
            math::Clamp(position.x, bounds.min.x, bounds.max.x),
            math::Clamp(position.y, bounds.min.y, bounds.max.y),
            math::Clamp(position.z, bounds.min.z, bounds.max.z)
        };
        const Float distance = math::GetLength(closest - position);
        if (distance > def.radius)
        {
            continue;
        }
        const FVec3 center = player.move.position + FVec3{0.0f, 0.9f, 0.0f};
        if (distance > 0.6f && !arena.HasLineOfSight(position, center))
        {
            continue;
        }
        const Bool self = i == owner;
        if (self && projectile.kind == ProjectileKind::METEOR)
        {
            continue;
        }
        if (projectile.kind == ProjectileKind::GRAV)
        {
            // Everyone in the field, the shooter included, starts to float.
            ApplyImpulse(i, FVec3{0.0f, 6.0f, 0.0f});
            Damage(i, owner, self ? 0 : def.damage, def.source, false);
            StartStatus(i, owner, StatusKind::FLOAT);
            continue;
        }
        // Grenades and mines keep their punch further out.
        const Bool thrown = projectile.kind == ProjectileKind::GRENADE || projectile.kind == ProjectileKind::MINE;
        const Float scale = 1.0f - (thrown ? 0.5f : 0.65f) * (distance / def.radius);
        Float amount = static_cast<Float>(def.damage) * scale;
        if (self)
        {
            amount *= 0.45f;
        }
        const FVec3 push_direction =
            math::GetNormalized(center - position + FVec3{0.0f, 0.4f, 0.0f});
        ApplyImpulse(i, push_direction * (def.knockback * scale * (self ? 1.25f : 1.0f)));
        if (owner < 0 && IsHazard(def.source))
        {
            HazardDamage(i, static_cast<Int16>(amount), def.source);
        }
        else
        {
            Damage(i, owner, static_cast<Int16>(amount), def.source, false);
        }
    }

    // Monsters caught in the blast. Collected first: a Boomer that dies here goes off itself.
    if (projectile.kind == ProjectileKind::GRAV)
    {
        return;
    }
    std::vector<std::pair<UInt8, Int16>> hurt;
    for (const Monster &monster : monsters)
    {
        const primitive::AxisAlignedBox bounds = MonsterBounds(monster);
        const FVec3 closest{math::Clamp(position.x, bounds.min.x, bounds.max.x),
                            math::Clamp(position.y, bounds.min.y, bounds.max.y),
                            math::Clamp(position.z, bounds.min.z, bounds.max.z)};
        const Float distance = math::GetLength(closest - position);
        if (distance <= def.radius && MonsterPresence(monster) > 0.5f)
        {
            hurt.emplace_back(monster.id, static_cast<Int16>(static_cast<Float>(def.damage) * (1.0f - 0.5f * distance / def.radius)));
        }
    }
    for (size_t h = 0; h < hazardStates.size() && h < arena.hazards.size(); ++h)
    {
        if (arena.hazards[h].kind != HazardKind::MAW || !MawShootable(hazardStates[h]))
        {
            continue;
        }
        const Float distance = MawDistance(hazardStates[h], position);
        if (distance <= def.radius)
        {
            DamageMaw(h, owner, static_cast<Int16>(static_cast<Float>(def.damage) * (1.0f - 0.5f * distance / def.radius)));
        }
    }
    for (const auto &[id, amount] : hurt)
    {
        for (size_t m = 0; m < monsters.size(); ++m)
        {
            if (monsters[m].id == id)
            {
                DamageMonster(m, owner, amount);
                break;
            }
        }
    }
}

void World::Slip(const int victim, const int attacker, const FVec3 &heading)
{
    Player &player = players[victim];
    if (!player.active || !player.alive || player.slipTimer > 0.0f || Untouchable(player))
    {
        return;
    }
    player.slipTimer = SLIP_SECONDS;
    player.slipBy = static_cast<Int8>(attacker);
    player.emote = Emote::NONE;
    GameEvent event;
    event.type = EventType::SLIP;
    event.a = static_cast<UInt8>(victim);
    event.b = static_cast<UInt8>(attacker);
    event.p0 = player.move.position;
    event.p1 = heading;
    EmitEvent(event);
    ApplyImpulse(victim, FVec3{heading.x * SLIP_SPEED, 3.5f, heading.z * SLIP_SPEED});
    Damage(victim, attacker, SLIP_DAMAGE, DamageSource::PEEL, false);
}

void World::ApplyImpulse(const int player_id, const FVec3 &impulse)
{
    Player &player = players[player_id];
    if (Untouchable(player))
    {
        return;
    }
    FVec3 push = impulse;
    if (math::GetLength(push) > 3.0f)
    {
        push.y = std::max(push.y, 2.5f);
    }
    if (player.control == PlayerControl::LOCAL || player.control == PlayerControl::BOT)
    {
        player.move.velocity = player.move.velocity + push;
        if (push.y > 0.5f)
        {
            player.move.onGround = false;
        }
        return;
    }
    if (player.control == PlayerControl::REMOTE)
    {
        GameEvent event;
        event.type = EventType::IMPULSE;
        event.a = static_cast<UInt8>(player_id);
        event.p0 = push;
        EmitEvent(event);
    }
}

void World::Damage(
    const int victim, const int attacker, const Int16 amount, const DamageSource source,
    const Bool headshot
)
{
    Player &player = players[victim];
    if (!player.alive || match.phase != MatchPhase::PLAYING || amount <= 0 || Untouchable(player))
    {
        return;
    }
    // No hurting your own side in Infected.
    if (attacker >= 0 && attacker != victim && SameTeam(attacker, victim) && !IsHazard(source))
    {
        return;
    }
    // A frozen player shatters from any solid hit.
    if (player.freezeTimer > 0.0f && amount >= SHATTER_DAMAGE)
    {
        Kill(victim, attacker, DamageSource::SHATTER, false);
        return;
    }
    // A chicken dies to anything.
    if (player.chickenTimer > 0.0f)
    {
        Kill(victim, attacker, DamageSource::POLYMORPH, false);
        return;
    }
    // Shrunk attackers hit like it; Overkill hits ten times as hard; titans shrug most of it off.
    Int16 dealt = amount;
    if (attacker >= 0 && attacker != victim && players[attacker].shrinkTimer > 0.0f && !IsHazard(source))
    {
        dealt = static_cast<Int16>(std::max(1, amount / 2));
    }
    if (attacker >= 0 && attacker != victim && players[attacker].power == PowerKind::OVERKILL && !IsHazard(source))
    {
        // Everything hits like a truck: at least enough to drop a full-health player.
        dealt = static_cast<Int16>(std::min(1000, std::max(150, dealt * 10)));
    }
    // Titans shrug most of it off; a rampage is hard to stop.
    if (player.power == PowerKind::TITAN)
    {
        dealt = static_cast<Int16>(std::max(1, dealt / 5));
    }
    else if (player.power == PowerKind::MAW)
    {
        dealt = static_cast<Int16>(std::max(1, dealt / 3));
    }
    else if (player.power == PowerKind::RAMPAGE)
    {
        dealt = static_cast<Int16>(std::max(1, dealt / 2));
    }
    const auto absorbed = static_cast<Int16>(
        std::min<int>(player.armor, static_cast<int>(static_cast<Float>(dealt) * 2.0f / 3.0f))
    );
    player.armor = static_cast<Int16>(player.armor - absorbed);
    player.health = static_cast<Int16>(player.health - (dealt - absorbed));
    if (!IsHazard(source))
    {
        player.lastDamageFrom = static_cast<Int16>(attacker);
        player.lastDamageTime = time;
    }

    GameEvent event;
    event.type = EventType::HIT;
    event.a = ToEventPlayer(attacker);
    event.b = static_cast<UInt8>(victim);
    event.c = static_cast<UInt8>(std::min<int>(dealt, 255));
    event.p0 = player.move.position + FVec3{0.0f, 1.2f, 0.0f};
    // Where the damage came from, so clients can spray blood away from it.
    event.p1 = attacker >= 0 && attacker != victim && !IsHazard(source)
                   ? EyePosition(players[attacker].move)
                   : event.p0 + FVec3{0.0f, -1.0f, 0.0f};
    EmitEvent(event);

    if (player.health <= 0)
    {
        Kill(victim, attacker, source, headshot);
    }
}

void World::Kill(const int victim, int attacker, const DamageSource source, const Bool headshot)
{
    Player &player = players[victim];
    if (Untouchable(player))
    {
        // Mid-finisher: nothing gets through (the finisher clears this before its own kill).
        return;
    }
    if (attacker >= 0 && attacker < MAX_PLAYERS && attacker != victim && SameTeam(attacker, victim))
    {
        // Teammates can't kill each other; knocked into a hazard by one, it's on you.
        if (!IsHazard(source))
        {
            return;
        }
        attacker = -1;
    }
    player.alive = false;
    player.deadTime = 0.0f;
    player.danceTimer = 0.0f;
    player.floatTimer = 0.0f;
    player.slamming = false;
    player.chickenTimer = 0.0f;
    player.rocketTimer = 0.0f;
    player.chargeTimer = 0.0f;
    if (player.power == PowerKind::MAW)
    {
        // The Maw's power spills out where it fell, for anyone brave enough to grab it.
        DropPickup(PickupKind::POWER_MAW, player.move.position);
    }
    player.power = PowerKind::NONE;
    player.powerTimer = 0.0f;
    player.emote = Emote::NONE;
    player.wantsRespawn = false;
    player.health = std::min<Int16>(player.health, 0);
    player.deaths = static_cast<Int16>(player.deaths + 1);

    const Bool suicide = attacker < 0 || attacker == victim;
    if (suicide)
    {
        player.frags = static_cast<Int16>(player.frags - 1);
    }
    else
    {
        players[attacker].frags = static_cast<Int16>(players[attacker].frags + 1);
        // Bots sometimes gloat after a kill.
        if (players[attacker].control == PlayerControl::BOT && random.NextUnit() < 0.35f)
        {
            players[attacker].brain.tauntTimer = random.NextRange(0.4f, 1.0f);
        }
    }

    GameEvent event;
    event.type = EventType::KILL;
    event.a = suicide ? static_cast<UInt8>(victim) : ToEventPlayer(attacker);
    event.b = static_cast<UInt8>(victim);
    event.c = static_cast<UInt8>(static_cast<UInt8>(source) | (headshot ? 0x80 : 0x00));
    event.p0 = player.move.position;
    event.p1 = player.move.velocity;
    EmitEvent(event);

    if (!suicide && !InfectedMode() && players[attacker].frags >= settings.fragLimit)
    {
        match.phase = MatchPhase::ENDED;
        match.endTimer = MATCH_END_SECONDS;
        match.winner = attacker;
        GameEvent end;
        end.type = EventType::MATCH_END;
        end.a = static_cast<UInt8>(attacker);
        EmitEvent(end);
    }
}

void World::StepMatch(const Float delta_seconds)
{
    if (match.phase == MatchPhase::PLAYING)
    {
        match.timeRemaining -= delta_seconds;
        if (match.timeRemaining <= 0.0f && InfectedMode())
        {
            match.timeRemaining = 0.0f;
            EndInfectedRound(true);
        }
        else if (match.timeRemaining <= 0.0f)
        {
            match.timeRemaining = 0.0f;
            int best = -1;
            for (int i = 0; i < MAX_PLAYERS; ++i)
            {
                if (players[i].active && (best < 0 || players[i].frags > players[best].frags))
                {
                    best = i;
                }
            }
            match.phase = MatchPhase::ENDED;
            match.endTimer = MATCH_END_SECONDS;
            match.winner = best;
            GameEvent end;
            end.type = EventType::MATCH_END;
            end.a = ToEventPlayer(best);
            EmitEvent(end);
        }
        return;
    }
    match.endTimer -= delta_seconds;
    if (match.endTimer <= 0.0f)
    {
        RestartMatch();
    }
}

Bool World::TryGivePickup(Player &player, const PickupKind kind)
{
    // Zombies only take health.
    if (player.infected && kind != PickupKind::HEALTH && kind != PickupKind::MEGA_HEALTH)
    {
        return false;
    }
    const auto give_ammo = [&player](const WeaponId weapon, const Int16 amount)
    {
        const int index = static_cast<int>(weapon);
        // (No ammo packs in the arenas any more; this just tops up the magazine.)
        const Int16 max_ammo = WeaponMagazine(weapon);
        if (player.ammo[index] >= max_ammo)
        {
            return false;
        }
        player.ammo[index] = std::min<Int16>(max_ammo, static_cast<Int16>(player.ammo[index] + amount));
        return true;
    };
    const auto give_weapon = [&player](const WeaponId weapon)
    {
        // A gun you already have comes with a fresh magazine.
        const int index = static_cast<int>(weapon);
        const Bool is_new = !player.hasWeapon[index];
        player.hasWeapon[index] = true;
        const Bool got_ammo = player.ammo[index] < WeaponMagazine(weapon);
        player.ammo[index] = WeaponMagazine(weapon);
        if (player.reloadWeapon == weapon)
        {
            player.reloadTimer = 0.0f;
        }
        if (is_new && player.control != PlayerControl::REMOTE)
        {
            player.weapon = weapon;
        }
        return is_new || got_ammo;
    };

    switch (kind)
    {
    case PickupKind::HEALTH:
        if (player.health >= MAX_HEALTH)
        {
            return false;
        }
        player.health = std::min<Int16>(MAX_HEALTH, static_cast<Int16>(player.health + 25));
        return true;
    case PickupKind::MEGA_HEALTH:
        if (player.health >= MAX_MEGA_HEALTH)
        {
            return false;
        }
        player.health = std::min<Int16>(MAX_MEGA_HEALTH, static_cast<Int16>(player.health + 100));
        return true;
    case PickupKind::ARMOR:
        if (player.armor >= MAX_ARMOR)
        {
            return false;
        }
        player.armor = std::min<Int16>(MAX_ARMOR, static_cast<Int16>(player.armor + 50));
        return true;
    case PickupKind::WEAPON_NOVA:
        return give_weapon(WeaponId::NOVA);
    case PickupKind::WEAPON_RAIL:
        return give_weapon(WeaponId::RAIL);
    case PickupKind::AMMO_RIFLE:
        return give_ammo(WeaponId::RIFLE, GetWeaponDef(WeaponId::RIFLE).pickupAmmo);
    case PickupKind::AMMO_NOVA:
        return give_ammo(WeaponId::NOVA, GetWeaponDef(WeaponId::NOVA).pickupAmmo);
    case PickupKind::AMMO_RAIL:
        return give_ammo(WeaponId::RAIL, GetWeaponDef(WeaponId::RAIL).pickupAmmo);
    case PickupKind::WEAPON_SCATTER:
        return give_weapon(WeaponId::SCATTER);
    case PickupKind::WEAPON_DUBSTEP:
        return give_weapon(WeaponId::DUBSTEP);
    case PickupKind::WEAPON_PEEL:
        return give_weapon(WeaponId::PEEL);
    case PickupKind::AMMO_SCATTER:
        return give_ammo(WeaponId::SCATTER, GetWeaponDef(WeaponId::SCATTER).pickupAmmo);
    case PickupKind::AMMO_DUBSTEP:
        return give_ammo(WeaponId::DUBSTEP, GetWeaponDef(WeaponId::DUBSTEP).pickupAmmo);
    case PickupKind::AMMO_PEEL:
        return give_ammo(WeaponId::PEEL, GetWeaponDef(WeaponId::PEEL).pickupAmmo);
    case PickupKind::WEAPON_CRICKET:
        return give_weapon(WeaponId::CRICKET);
    case PickupKind::AMMO_CRICKET:
        return give_ammo(WeaponId::CRICKET, GetWeaponDef(WeaponId::CRICKET).pickupAmmo);
    case PickupKind::WEAPON_GRAV:
        return give_weapon(WeaponId::GRAV);
    case PickupKind::WEAPON_SHRINK:
        return give_weapon(WeaponId::SHRINK);
    case PickupKind::WEAPON_SWAP:
        return give_weapon(WeaponId::SWAP);
    case PickupKind::WEAPON_SINGULARITY:
        return give_weapon(WeaponId::SINGULARITY);
    case PickupKind::WEAPON_FREEZE:
        return give_weapon(WeaponId::FREEZE);
    case PickupKind::WEAPON_CLUCKER:
        return give_weapon(WeaponId::CLUCKER);
    case PickupKind::WEAPON_BEES:
        return give_weapon(WeaponId::BEES);
    case PickupKind::WEAPON_ANVIL:
        return give_weapon(WeaponId::ANVIL);
    case PickupKind::WEAPON_POLYMORPH:
        return give_weapon(WeaponId::POLYMORPH);
    case PickupKind::WEAPON_BOWLING:
        return give_weapon(WeaponId::BOWLING);
    case PickupKind::WEAPON_GAZE:
        return give_weapon(WeaponId::GAZE);
    case PickupKind::WEAPON_BUDDY:
        return give_weapon(WeaponId::BUDDY);
    case PickupKind::WEAPON_JELLY:
        return give_weapon(WeaponId::JELLY);
    case PickupKind::POWER_TITAN:
    case PickupKind::POWER_RAMPAGE:
    case PickupKind::POWER_OVERKILL:
    case PickupKind::POWER_LASER:
    case PickupKind::POWER_GLUTTON:
    case PickupKind::POWER_METEOR:
    case PickupKind::POWER_MAW:
    {
        if (player.chickenTimer > 0.0f)
        {
            return false;
        }
        // There's only ever one Maw: not while someone else is it.
        if (kind == PickupKind::POWER_MAW)
        {
            for (const Player &other : players)
            {
                if (&other != &player && other.active && other.alive && other.power == PowerKind::MAW)
                {
                    return false;
                }
            }
            // The arena's own Maw slinks off while you're it.
            for (size_t h = 0; h < hazardStates.size() && h < arena.hazards.size(); ++h)
            {
                if (arena.hazards[h].kind == HazardKind::MAW)
                {
                    SendMawAway(h);
                }
            }
        }
        player.power = PowerOf(kind);
        player.powerTimer = PowerSeconds(player.power);
        player.stamina = 1.0f;
        player.exhausted = false;
        player.laserTimer = 0.5f;
        player.fallPeak = 0.0f;
        GameEvent event;
        event.type = EventType::POWER;
        event.a = static_cast<UInt8>(&player - players.data());
        event.b = static_cast<UInt8>(player.power);
        event.p0 = player.move.position;
        EmitEvent(event);
        return true;
    }
    case PickupKind::GRENADES:
        if (player.grenades >= MAX_GRENADES)
        {
            return false;
        }
        player.grenades = std::min<Int16>(MAX_GRENADES, static_cast<Int16>(player.grenades + 2));
        return true;
    case PickupKind::MINES:
        if (player.mines >= MAX_MINES)
        {
            return false;
        }
        player.mines = std::min<Int16>(MAX_MINES, static_cast<Int16>(player.mines + 2));
        return true;
    default:
        return false;
    }
}

void World::HazardDamage(const int victim, const Int16 amount, const DamageSource source)
{
    const Player &player = players[victim];
    int attacker = -1;
    if (player.lastDamageFrom >= 0 && player.lastDamageFrom != victim && time - player.lastDamageTime < 4.0f &&
        players[player.lastDamageFrom].active)
    {
        attacker = player.lastDamageFrom;
    }
    Damage(victim, attacker, amount, source, false);
}

void World::StepHazards(const Float delta_seconds)
{
    hazardClock = time;
    if (hazardStates.size() != arena.hazards.size())
    {
        ResetHazards();
    }
    StepBurning(delta_seconds);
    const auto feet_in = [](const Player &player, const primitive::AxisAlignedBox &area, const Float margin)
    {
        const FVec3 &p = player.move.position;
        return p.x > area.min.x - margin && p.x < area.max.x + margin && p.z > area.min.z - margin &&
               p.z < area.max.z + margin && p.y >= area.min.y && p.y <= area.max.y;
    };
    for (size_t h = 0; h < arena.hazards.size(); ++h)
    {
        const Hazard &hazard = arena.hazards[h];
        HazardState &state = hazardStates[h];
        const auto emit = [&](const HazardAction action, const int player, const FVec3 &position)
        {
            GameEvent event;
            event.type = EventType::HAZARD;
            event.a = ToEventPlayer(player);
            event.b = static_cast<UInt8>(action);
            event.c = static_cast<UInt8>(h);
            event.p0 = position;
            EmitEvent(event);
        };
        switch (hazard.kind)
        {
        case HazardKind::LAVA:
            for (int i = 0; i < MAX_PLAYERS; ++i)
            {
                Player &player = players[i];
                if (!player.active || !player.alive || !feet_in(player, hazard.area, PLAYER_HALF_WIDTH * 0.5f))
                {
                    continue;
                }
                // Climbing out doesn't put the fire out right away.
                player.burnTimer = 1.6f;
                player.lavaTimer -= delta_seconds;
                if (player.lavaTimer <= 0.0f)
                {
                    player.lavaTimer = 0.2f;
                    emit(HazardAction::LAVA_BURN, i, player.move.position);
                    HazardDamage(i, 20, DamageSource::LAVA);
                }
            }
            break;
        case HazardKind::SPIKES:
        {
            const int cycle = static_cast<int>((hazardClock + hazard.phase) / SPIKE_PERIOD);
            if (cycle != state.cycle)
            {
                state.cycle = cycle;
                state.hitMask = 0;
            }
            const Float extension = SpikeExtension(hazard, hazardClock);
            const Float t = std::fmod(hazardClock + hazard.phase, SPIKE_PERIOD);
            if (t >= SPIKE_FIRE && t - delta_seconds < SPIKE_FIRE)
            {
                emit(HazardAction::SPIKES_FIRE, -1, hazard.position);
            }
            if (extension < 0.5f)
            {
                break;
            }
            for (int i = 0; i < MAX_PLAYERS; ++i)
            {
                Player &player = players[i];
                if (!player.active || !player.alive || (state.hitMask & (1U << i)) != 0 ||
                    !feet_in(player, hazard.area, PLAYER_HALF_WIDTH))
                {
                    continue;
                }
                state.hitMask |= 1U << i;
                ApplyImpulse(i, FVec3{0.0f, 11.0f, 0.0f});
                HazardDamage(i, 90, DamageSource::SPIKES);
            }
            break;
        }
        case HazardKind::MAW:
        {
            StepMawComings(h, delta_seconds);
            if (state.away || state.phase != MonsterPhase::ACTIVE)
            {
                break;
            }
            StepMaw(h, delta_seconds);
            UpdateMawBody(state);
            const FVec3 bite = MawBiteCenter(state.position, state.yaw);
            const auto in_reach = [&](const Player &player, const Float radius)
            {
                const FVec3 d = player.move.position - bite;
                return player.active && player.alive && d.y > -0.5f && d.y < 1.8f &&
                       std::sqrt(d.x * d.x + d.z * d.z) < radius;
            };
            state.timer += delta_seconds;
            if (state.maw == MawState::IDLE)
            {
                for (int i = 0; i < MAX_PLAYERS; ++i)
                {
                    if (in_reach(players[i], MAW_BITE_RADIUS))
                    {
                        state.maw = MawState::WINDUP;
                        state.timer = 0.0f;
                        emit(HazardAction::MAW_WINDUP, i, state.position);
                        break;
                    }
                }
            }
            else if (state.maw == MawState::WINDUP && state.timer >= MAW_WINDUP)
            {
                state.maw = MawState::COOLDOWN;
                state.timer = 0.0f;
                int eaten = -1;
                for (int i = 0; i < MAX_PLAYERS; ++i)
                {
                    // The snap reaches a little further than the trigger.
                    if (in_reach(players[i], MAW_BITE_RADIUS + 0.5f))
                    {
                        eaten = i;
                        HazardDamage(i, 500, DamageSource::MAW);
                    }
                }
                emit(HazardAction::MAW_BITE, eaten, bite);
            }
            else if (state.maw == MawState::COOLDOWN && state.timer >= MAW_COOLDOWN)
            {
                state.maw = MawState::IDLE;
                state.timer = 0.0f;
            }
            break;
        }
        }
    }
}

void World::StepBurning(const Float delta_seconds)
{
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player &player = players[i];
        if (!player.active || !player.alive || player.burnTimer <= 0.0f)
        {
            player.burnTimer = 0.0f;
            continue;
        }
        player.burnTimer -= delta_seconds;
        player.burnTick -= delta_seconds;
        if (player.burnTick <= 0.0f)
        {
            player.burnTick = 0.25f;
            HazardDamage(i, 6, DamageSource::LAVA);
        }
    }
}

void World::ResetHazards()
{
    hazardStates.assign(arena.hazards.size(), HazardState{});
    for (size_t h = 0; h < arena.hazards.size(); ++h)
    {
        const Hazard &hazard = arena.hazards[h];
        HazardState &state = hazardStates[h];
        state.position = hazard.position;
        state.yaw = hazard.yaw;
        state.renderPosition = hazard.position;
        state.renderYaw = hazard.yaw;
        state.stuckAnchor = hazard.position;
        state.stayTimer = random.NextRange(25.0f, 50.0f);
        // Only one Maw out at a time: any others start off away and wait their turn.
        if (hazard.kind == HazardKind::MAW && !MawSlotFree(h))
        {
            state.away = true;
            state.phase = MonsterPhase::LEAVING;
            state.stayTimer = random.NextRange(10.0f, 30.0f);
        }
    }
    // The maws keep to the ground floor: waypoints near y = 0 and the links between them.
    groundLinks.assign(arena.waypoints.size(), {});
    for (size_t i = 0; i < arena.waypoints.size(); ++i)
    {
        if (arena.waypoints[i].position.y > 0.6f)
        {
            continue;
        }
        for (const int link : arena.waypoints[i].links)
        {
            if (arena.waypoints[static_cast<size_t>(link)].position.y <= 0.6f)
            {
                groundLinks[i].push_back(link);
            }
        }
    }
}

Bool World::MawCanStand(const FVec3 &p) const
{
    // It slithers over anything low, like jump pads and the first step of a stair.
    if (arena.IsBlocked(primitive::AxisAlignedBox{p + FVec3{-0.45f, 0.4f, -0.45f}, p + FVec3{0.45f, 1.4f, 0.45f}}))
    {
        return false;
    }
    for (const Hazard &hazard : arena.hazards)
    {
        if (hazard.kind == HazardKind::MAW)
        {
            continue;
        }
        const primitive::AxisAlignedBox &area = hazard.area;
        if (p.x > area.min.x - 0.8f && p.x < area.max.x + 0.8f && p.z > area.min.z - 0.8f && p.z < area.max.z + 0.8f)
        {
            return false;
        }
    }
    // It needs floor under it.
    RayHit floor;
    return arena.RayCast(p + FVec3{0.0f, 0.4f, 0.0f}, {0.0f, -1.0f, 0.0f}, 0.7f, floor);
}

void World::StepMaw(const size_t index, const Float delta_seconds)
{
    HazardState &state = hazardStates[index];
    const auto nearest_ground = [&](const FVec3 &p)
    {
        int best = -1;
        Float best_distance = 1e9f;
        for (size_t i = 0; i < arena.waypoints.size(); ++i)
        {
            if (groundLinks[i].empty())
            {
                continue;
            }
            const Float d = math::GetLength(arena.waypoints[i].position - p);
            if (d < best_distance)
            {
                best_distance = d;
                best = static_cast<int>(i);
            }
        }
        return best;
    };
    // Breadth-first route over the ground-floor links.
    const auto route = [&](const int from, const int to)
    {
        std::vector<int> previous(arena.waypoints.size(), -2);
        std::vector<int> queue{from};
        previous[static_cast<size_t>(from)] = -1;
        for (size_t head = 0; head < queue.size(); ++head)
        {
            const int node = queue[head];
            if (node == to)
            {
                break;
            }
            for (const int next : groundLinks[static_cast<size_t>(node)])
            {
                if (previous[static_cast<size_t>(next)] == -2)
                {
                    previous[static_cast<size_t>(next)] = node;
                    queue.push_back(next);
                }
            }
        }
        std::vector<int> path;
        if (previous[static_cast<size_t>(to)] == -2)
        {
            return path;
        }
        for (int node = to; node >= 0; node = previous[static_cast<size_t>(node)])
        {
            path.push_back(node);
        }
        std::reverse(path.begin(), path.end());
        return path;
    };
    const auto wander = [&]()
    {
        const int from = nearest_ground(state.position);
        if (from < 0)
        {
            return;
        }
        for (int attempt = 0; attempt < 8; ++attempt)
        {
            const auto to = static_cast<int>(random.Next() % static_cast<UInt32>(arena.waypoints.size()));
            if (to == from || groundLinks[static_cast<size_t>(to)].empty())
            {
                continue;
            }
            state.path = route(from, to);
            state.pathIndex = 0;
            if (!state.path.empty())
            {
                return;
            }
        }
    };
    // A straight run to `target` with nothing in the way.
    const auto clear_run = [&](const FVec3 &target)
    {
        const FVec3 delta = target - state.position;
        const Float length = LengthXZ(delta);
        for (Float d = 0.6f; d < length; d += 0.6f)
        {
            if (!MawCanStand(state.position + FVec3{delta.x, 0.0f, delta.z} * (d / length)))
            {
                return false;
            }
        }
        return true;
    };

    // Hunt the closest player it can see on the ground floor and reach in a straight line.
    const int previous = state.hunting;
    state.hunting = -1;
    state.ignoreTimer -= delta_seconds;
    Float best = MAW_SIGHT;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (!player.active || !player.alive || std::fabs(player.move.position.y - state.position.y) > 1.0f ||
            (i == state.ignoring && state.ignoreTimer > 0.0f))
        {
            continue;
        }
        const Float distance = math::GetLength(player.move.position - state.position);
        if (distance < best &&
            arena.HasLineOfSight(state.position + FVec3{0.0f, 1.0f, 0.0f}, player.move.position + FVec3{0.0f, 1.0f, 0.0f}) &&
            clear_run(player.move.position))
        {
            best = distance;
            state.hunting = i;
        }
    }

    // Enraged: it charges whoever hurt it last, wherever they are, and doesn't give up.
    state.rageTimer = std::max(0.0f, state.rageTimer - delta_seconds);
    if (state.rageTimer > 0.0f && state.rageTarget >= 0 && state.rageTarget < MAX_PLAYERS &&
        players[state.rageTarget].active && players[state.rageTarget].alive)
    {
        state.hunting = state.rageTarget;
    }
    else if (state.rageTimer > 0.0f)
    {
        state.rageTimer = 0.0f;
        state.rageTarget = -1;
    }
    state.huntTime = state.hunting >= 0 && state.hunting == previous ? state.huntTime + delta_seconds : 0.0f;
    if (state.rageTimer > 0.0f)
    {
        state.huntTime = 0.0f;
    }
    if (state.huntTime > 7.0f)
    {
        state.ignoring = state.hunting;
        state.ignoreTimer = 6.0f;
        state.hunting = -1;
        state.huntTime = 0.0f;
        wander();
    }
    FVec3 target = state.position + FVec3{std::sin(state.yaw), 0.0f, std::cos(state.yaw)};
    if (state.hunting >= 0)
    {
        target = players[state.hunting].move.position;
    }
    else
    {
        if (state.pathIndex >= state.path.size())
        {
            wander();
        }
        while (state.pathIndex < state.path.size())
        {
            const FVec3 node = arena.waypoints[static_cast<size_t>(state.path[state.pathIndex])].position;
            if (LengthXZ(node - state.position) > 1.5f)
            {
                target = node;
                break;
            }
            ++state.pathIndex;
        }
    }

    Float speed = state.hunting >= 0 ? MAW_HUNT_SPEED : MAW_ROAM_SPEED;
    if (state.rageTimer > 0.0f)
    {
        speed *= MAW_RAGE_SPEEDUP;
    }
    if (state.maw == MawState::WINDUP)
    {
        speed = 0.0f;
    }
    else if (state.maw == MawState::COOLDOWN)
    {
        speed = 1.2f;
    }
    state.detourTimer -= delta_seconds;
    const Float desired = state.detourTimer > 0.0f ? state.detourYaw
                                                   : std::atan2(target.x - state.position.x, target.z - state.position.z);
    const Float turn = math::GetWrappedAngle(desired - state.yaw);
    const Float turn_rate = (state.hunting >= 0 ? 3.6f : 2.6f) * delta_seconds;
    state.yaw = math::GetWrappedAngle(state.yaw + math::Clamp(turn, -turn_rate, turn_rate));
    // Slow down for tight turns so the body curls instead of cutting corners.
    speed *= math::Clamp(1.2f - std::fabs(turn) * 0.5f, 0.3f, 1.0f);
    const FVec3 forward{std::sin(state.yaw), 0.0f, std::cos(state.yaw)};
    const FVec3 next = state.position + forward * (speed * delta_seconds);
    if (speed > 0.0f && MawCanStand(next + forward * 0.6f))
    {
        state.position = next;
    }
    else if (speed > 0.0f && state.detourTimer <= 0.0f)
    {
        // Blocked: pick the open heading closest to where it wants to go and commit to it.
        static constexpr Float OFFSETS[] = {0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 2.6f, -2.6f, 3.14f};
        for (const Float offset : OFFSETS)
        {
            const Float yaw = math::GetWrappedAngle(desired + offset);
            const FVec3 direction{std::sin(yaw), 0.0f, std::cos(yaw)};
            if (MawCanStand(state.position + direction * 1.0f) && MawCanStand(state.position + direction * 2.0f))
            {
                state.detourYaw = yaw;
                state.detourTimer = 0.9f;
                break;
            }
        }
    }

    state.stuckTimer += delta_seconds;
    if (state.stuckTimer > 3.0f)
    {
        if (math::GetLength(state.position - state.stuckAnchor) < 1.0f && state.maw == MawState::IDLE)
        {
            wander();
        }
        state.stuckTimer = 0.0f;
        state.stuckAnchor = state.position;
    }
}

void World::StepPickups(const Float delta_seconds)
{
    for (size_t index = 0; index < pickups.size(); ++index)
    {
        Pickup &pickup = pickups[index];
        if (!pickup.available)
        {
            pickup.respawnTimer -= delta_seconds;
            if (pickup.respawnTimer <= 0.0f)
            {
                pickup.available = true;
            }
            continue;
        }
        const FVec3 pickup_center = pickup.position + FVec3{0.0f, 0.6f, 0.0f};
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            Player &player = players[i];
            if (!player.active || !player.alive)
            {
                continue;
            }
            const FVec3 center = player.move.position + FVec3{0.0f, 0.9f, 0.0f};
            if (math::GetLength(center - pickup_center) > PICKUP_RADIUS)
            {
                continue;
            }
            if (!TryGivePickup(player, pickup.kind))
            {
                continue;
            }
            pickup.available = false;
            pickup.respawnTimer = PickupRespawnTime(pickup.kind);
            GameEvent event;
            event.type = EventType::PICKUP;
            event.a = static_cast<UInt8>(i);
            event.b = static_cast<UInt8>(pickup.kind);
            event.c = static_cast<UInt8>(index);
            event.p0 = pickup.position;
            EmitEvent(event);
            break;
        }
    }
}

FVec3 World::PickSpawn(const int player_id, Float &yaw)
{
    int best_index = 0;
    Float best_score = -1e9f;
    for (int s = 0; s < static_cast<int>(arena.spawnPoints.size()); ++s)
    {
        const FVec3 &spawn = arena.spawnPoints[s].position;
        // Zombies come back as far from the survivors as the map allows.
        const Bool zombie = InfectedMode() && players[player_id].infected;
        Float nearest = zombie ? 1000.0f : 100.0f;
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            const Player &player = players[i];
            if (i == player_id || !player.active || !player.alive || (zombie && player.infected))
            {
                continue;
            }
            nearest = std::min(nearest, math::GetLength(player.move.position - spawn));
        }
        if (zombie)
        {
            nearest *= 4.0f;
        }
        if (nearest < 1.5f)
        {
            continue;
        }
        const Float score = nearest + random.NextRange(0.0f, 8.0f);
        if (score > best_score)
        {
            best_score = score;
            best_index = s;
        }
    }
    yaw = arena.spawnPoints[best_index].yaw;
    return arena.spawnPoints[best_index].position;
}
} // namespace evo
