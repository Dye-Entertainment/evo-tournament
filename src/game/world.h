#pragma once
#include "game/arena.h"
#include "game/emotes.h"
#include "game/movement.h"

#include "compiled/warning_off.h"
#include <array>
#include <deque>
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace evo
{
constexpr int MAX_PLAYERS = 12;
constexpr int MAX_NAME_LENGTH = 15;
constexpr Int16 START_HEALTH = 100;
constexpr Int16 MAX_HEALTH = 100;
constexpr Int16 MAX_MEGA_HEALTH = 199;
constexpr Int16 MAX_ARMOR = 150;
constexpr Int16 MAX_GRENADES = 4;
constexpr Int16 MAX_MINES = 3;
// How many of a player's mines can be in the arena at once; placing another removes the oldest.
constexpr int MAX_ACTIVE_MINES = 3;
// Dubstep Gun: hold the beam on someone this long without a break and they start dancing.
constexpr Float DUBSTEP_LOCK_SECONDS = 1.1f;
// A gap longer than this between beam ticks breaks the lock.
constexpr Float DUBSTEP_LOCK_GAP = 0.45f;
constexpr Float DUBSTEP_RANGE = 45.0f;
// How long a banana peel slip leaves you helpless.
constexpr Float SLIP_SECONDS = 1.4f;
// Pause after a completed lock before the gun can lock again.
constexpr Float DUBSTEP_RECHARGE = 1.0f;
// Cricket: the shooter is thrown back this hard.
constexpr Float CRICKET_RECOIL = 14.0f;
// Grav Lifter: how long its victims float before being slammed back down.
constexpr Float FLOAT_SECONDS = 2.6f;
// Shrink Ray: how long a victim stays small, and how small.
constexpr Float SLAM_SPEED = 28.0f;
constexpr Float SHRINK_SECONDS = 6.0f;
constexpr Float SHRINK_SCALE = 0.4f;
// Freeze Ray: how long a victim stays frozen, and the hit that shatters them.
constexpr Float FREEZE_SECONDS = 2.5f;
constexpr Int16 SHATTER_DAMAGE = 20;
// Singularity: how long the black hole pulls, how far, and how hard.
constexpr Float SINGULARITY_SECONDS = 3.0f;
constexpr Float SINGULARITY_RADIUS = 13.0f;
// Melee: an instant kill at arm's length.
constexpr Float MELEE_RANGE = 2.5f;
constexpr Float MELEE_COOLDOWN = 0.9f;
// How long the swing animation runs.
constexpr Float MELEE_SWING = 0.42f;
constexpr Float MELEE_LUNGE = 7.0f;
// Poultry Ray: how long a victim stays a chicken. A chicken can't fight back and dies to any hit.
constexpr Float CHICKEN_SECONDS = 7.0f;
// Rectifier finisher: once the probe has gone in, the victim blasts off skywards like a firework
// and bursts after ROCKET_SECONDS.
constexpr Float ROCKET_SECONDS = 1.7f;
constexpr Float ROCKET_RISE = 26.0f;
// Titan power-up: how big the titan grows.
constexpr Float TITAN_SCALE = 2.2f;
// Glutton power-up: how far it pulls people in, and how close they get swallowed.
constexpr Float GLUTTON_RADIUS = 14.0f;
constexpr Float GLUTTON_BITE = 2.6f;
// Monsters and the Maw come and go through gates (or in a puff of smoke) this fast.
constexpr Float GATE_SECONDS = 1.6f;
constexpr Float POOF_SECONDS = 0.35f;
constexpr int MAX_MONSTERS = 8;
constexpr int MAX_DROPS = 6;
// Crates fall this fast, and stay this long once they land.
constexpr Float DROP_FALL_SPEED = 14.0f;
constexpr Float DROP_LIFETIME = 30.0f;

enum class WeaponId : UInt8
{
    RIFLE,
    NOVA,
    RAIL,
    SCATTER,
    DUBSTEP,
    // Banana Peel Mortar (replaced the Ripper disc launcher).
    PEEL,
    CRICKET,
    GRAV,
    SHRINK,
    SWAP,
    SINGULARITY,
    FREEZE,
    CLUCKER,
    BEES,
    ANVIL,
    POLYMORPH,
    BOWLING,
    // Monster guns, dropped by the monster they're made from.
    // Gazer Eye: charges up, then a ray that goes through everyone in a line.
    GAZE,
    // Boomer Pack: a little walking bomb that runs at the nearest enemy and goes off.
    BUDDY,
    // Thumper Cannon: a jelly cube that leaps at enemies and crushes them on each landing.
    JELLY,
    COUNT
};

// Ammo is endless: every gun holds a magazine and reloads, slower the stronger it is.
[[nodiscard]]
Int16 WeaponMagazine(WeaponId weapon);
[[nodiscard]]
Float WeaponReloadTime(WeaponId weapon);

// Weapons below this can turn up in a spawn loadout; monster guns only come from monsters.
constexpr int LOADOUT_WEAPONS = static_cast<int>(WeaponId::GAZE);

constexpr int WEAPON_COUNT = static_cast<int>(WeaponId::COUNT);

// What kind of thing is in flight (or lying in the arena).
enum class ProjectileKind : UInt8
{
    NOVA,
    // Never in flight: the blast of a Dubstep Gun victim going off when the bass drops.
    BASS,
    // Thrown by hand: bounces, bursts when its fuse runs out.
    GRENADE,
    MINE,
    // Banana peel: lobbed; lies where it lands, and whoever steps on it slips and skids helplessly.
    PEEL,
    // Cricket pellet: tiny, fast, and bursts with enormous knockback.
    CRICKET,
    // Grav Lifter orb: bursts into a field that sets everyone in it floating.
    GRAV,
    // Lobbed; where it lands it opens a black hole that pulls everyone in, then collapses.
    SINGULARITY,
    // An exploding chicken that homes in on the nearest enemy.
    CHICKEN,
    // A small angry bee that drifts after the nearest enemy and stings.
    BEE,
    // An anvil falling out of the sky onto where the shooter aimed.
    ANVIL,
    // A bowling ball that rolls along the floor and flattens whoever it hits.
    BOWLING,
    // Never in flight: a Boomer monster going off.
    BOOMER,
    // Never in flight: a Meteor Boots landing.
    METEOR,
    // Boomer Pack's walking bomb.
    BUDDY,
    // Thumper Cannon's jelly cube: bursts with a crushing shockwave every time it lands.
    JELLY,
    // A zombie's projectile vomit: splatters and slows survivors.
    VOMIT,
    COUNT
};

struct WeaponDef
{
    const Char *name;
    Float fireInterval;
    Int16 damage;
    Int16 maxAmmo;
    Int16 startAmmo;
    Int16 pickupAmmo;
    Bool hitscan;
    Float spread;
    Float projectileSpeed;
    Float splashRadius;
    Int16 splashDamage;
    Float knockback;
    Float headshotMultiplier;
    FVec3 color;
    // Hitscan pellets per shot (Scattergun) and how far they fan out.
    int pellets = 1;
    Float pelletSpread = 0.0f;
    ProjectileKind projectile = ProjectileKind::NOVA;
};

const WeaponDef &GetWeaponDef(WeaponId weapon);

// What dealt the damage, for the kill feed. The first values match WeaponId.
enum class DamageSource : UInt8
{
    RIFLE,
    NOVA,
    RAIL,
    SCATTER,
    DUBSTEP,
    // Banana Peel Mortar (replaced the Ripper disc launcher).
    PEEL,
    CRICKET,
    GRAV,
    SHRINK,
    SWAP,
    SINGULARITY,
    FREEZE,
    CLUCKER,
    BEES,
    ANVIL,
    POLYMORPH,
    BOWLING,
    GAZE,
    BUDDY,
    JELLY,
    GRENADE,
    MINE,
    LAVA,
    SPIKES,
    MAW,
    // Finishers: the lightsaber (the original melee blade), the Rectifier and the air pump.
    MELEE,
    RECTIFIER,
    PUMP,
    // Stepped on while shrunk.
    SQUASH,
    // Hit hard while frozen.
    SHATTER,
    // Monsters.
    GAZER,
    BOOMER,
    THUMPER,
    // Power-ups.
    STOMP,
    RAMPAGE,
    LASER,
    DEVOUR,
    METEOR,
    // Not damage: a kill-feed line for someone turned in Infected.
    INFECTED,
    COUNT
};

[[nodiscard]]
inline Bool IsHazard(const DamageSource source)
{
    return source == DamageSource::LAVA || source == DamageSource::SPIKES || source == DamageSource::MAW ||
           source == DamageSource::GAZER || source == DamageSource::BOOMER || source == DamageSource::THUMPER;
}

[[nodiscard]]
inline DamageSource SourceOf(const WeaponId weapon)
{
    return static_cast<DamageSource>(weapon);
}

[[nodiscard]]
const Char *DamageSourceName(DamageSource source);

[[nodiscard]]
Bool IsExplosive(DamageSource source);

[[nodiscard]]
FVec3 DamageSourceColor(DamageSource source);

// Blast settings of things that explode.
struct BlastDef
{
    Float radius;
    Int16 damage;
    Float knockback;
    DamageSource source;
};

[[nodiscard]]
const BlastDef &GetBlastDef(ProjectileKind kind);

// The kick a Cricket shot gives its shooter, firing along `direction`.
[[nodiscard]]
FVec3 CricketRecoil(const FVec3 &direction);

// Timed power-ups that come down in sky crates; every one of them kills on contact somehow.
enum class PowerKind : UInt8
{
    NONE,
    // Grow huge and stomp anyone you walk over.
    TITAN,
    // Run very fast and splatter anyone you run into.
    RAMPAGE,
    // Every hit you deal does ten times the damage.
    OVERKILL,
    // Deadly beams shoot from your eyes along your aim, about once a second.
    LASER,
    // Pull everyone nearby in and swallow them whole.
    GLUTTON,
    // Moon jumps; every hard landing blows a crater that kills everyone around.
    METEOR,
    // You become the Maw: a huge serpent that eats whoever it slithers into.
    MAW,
    COUNT
};

[[nodiscard]]
Float PowerSeconds(PowerKind kind);
[[nodiscard]]
const Char *PowerName(PowerKind kind);
[[nodiscard]]
const Char *PowerHint(PowerKind kind);
[[nodiscard]]
FVec3 PowerColor(PowerKind kind);
[[nodiscard]]
PowerKind PowerOf(PickupKind kind);

// The melee finisher a player picked in the menu. Landing a melee hit locks both players into its
// animation: the attacker can't be hurt until it ends, and the victim dies at the end of it.
enum class FinisherId : UInt8
{
    // Four slashes take the limbs off one by one.
    SABER,
    // A probe up the behind, then off into the sky like a firework.
    RECTIFIER,
    // A hose in the mouth, pumped up until they pop.
    PUMP,
    COUNT
};

constexpr int FINISHER_COUNT = static_cast<int>(FinisherId::COUNT);

[[nodiscard]]
inline FinisherId FinisherFromIndex(const int index)
{
    return index >= 0 && index < FINISHER_COUNT ? static_cast<FinisherId>(index) : FinisherId::SABER;
}
[[nodiscard]]
const Char *FinisherName(FinisherId finisher);
[[nodiscard]]
const Char *FinisherDescription(FinisherId finisher);
[[nodiscard]]
FVec3 FinisherColor(FinisherId finisher);
// How long the whole animation runs.
[[nodiscard]]
Float FinisherSeconds(FinisherId finisher);

// Lightsaber: the cut that takes off limb n (bit n of SeveredLimbs: right arm, left arm, right
// leg, left leg) comes this many seconds in; the torso drops once both legs are gone.
constexpr Float SABER_FIRST_CUT = 0.4f;
constexpr Float SABER_CUT_GAP = 0.32f;
constexpr int LIMB_COUNT = 4;
[[nodiscard]]
UInt8 SeveredLimbs(Float finish_time);
// Rectifier: the probe goes in this far in; the rest is the fuse fizzing.
constexpr Float RECTIFIER_STAB = 0.35f;
// Air pump: the hose goes in, then this many strokes; how swollen the victim is (0 to 1).
constexpr Float PUMP_HOSE = 0.35f;
constexpr int PUMP_STROKES = 5;
constexpr Float PUMP_STROKE = 0.3f;
[[nodiscard]]
Float PumpSwell(Float finish_time);
// Where the pump handle is during a stroke: 0 pushed down, 1 pulled up.
[[nodiscard]]
Float PumpHandle(Float finish_time);

enum class PlayerControl : UInt8
{
    NONE,
    LOCAL,
    BOT,
    REMOTE,
    REPLICA
};

struct BotBrain
{
    int target = -1;
    Float targetLastSeen = -100.0f;
    FVec3 targetLastPosition;
    std::vector<int> path;
    int pathIndex = 0;
    FVec3 goalPosition;
    Bool hasGoal = false;
    Float repathTimer = 0.0f;
    Float stuckTimer = 0.0f;
    Float strafeTimer = 0.0f;
    Float strafeDirection = 1.0f;
    Float reactionTimer = 0.0f;
    Float thinkTimer = 0.0f;
    Float dodgeTimer = 3.0f;
    Float aimErrorYaw = 0.0f;
    Float aimErrorPitch = 0.0f;
    Float burstTimer = -1.0f;
    Float burstPause = 0.0f;
    Float throwTimer = 4.0f;
    // Stuck somewhere the routes don't reach: run this way for a moment to get out.
    Float escapeTimer = 0.0f;
    FVec3 escapeDirection;
    // Riding a jump pad's arc: hands off the controls until landing.
    Bool padFlight = false;
    // Counts down to a victory emote after a kill.
    Float tauntTimer = 0.0f;
    Float mineTimer = 10.0f;
    Float skill = 0.5f;
};

struct Player
{
    Bool active = false;
    PlayerControl control = PlayerControl::NONE;
    int peer = -1;
    std::string name;
    UInt8 colorIndex = 0;
    // Which model the player is drawn as (a CharacterId), and their melee finisher (a FinisherId).
    UInt8 character = 0;
    UInt8 finisher = 0;
    MoveState move;
    Float yaw = 0.0f;
    Float pitch = 0.0f;
    Int16 health = START_HEALTH;
    Int16 armor = 0;
    Bool alive = false;
    Float deadTime = 0.0f;
    Bool wantsRespawn = false;
    WeaponId weapon = WeaponId::RIFLE;
    std::array<Bool, WEAPON_COUNT> hasWeapon{};
    std::array<Int16, WEAPON_COUNT> ammo{};
    Float fireCooldown = 0.0f;
    Int16 grenades = 0;
    Int16 mines = 0;
    Float throwCooldown = 0.0f;
    Int16 frags = 0;
    Int16 deaths = 0;
    UInt8 spawnCount = 0;
    Float lastHeard = 0.0f;
    Float healthDecayTimer = 0.0f;
    Int16 lastDamageFrom = -1;
    Float lastDamageTime = -100.0f;
    // Time until the lava burns again while standing in it.
    Float lavaTimer = 0.0f;
    // Hit by the Dubstep Gun: dances helplessly until this runs out, then explodes.
    Float danceTimer = 0.0f;
    Int16 danceBy = -1;
    // Dubstep Gun: who the beam is locked onto, for how long, and when the beam last touched them.
    Int16 lockTarget = -1;
    Float lockTime = 0.0f;
    Float lockLast = -100.0f;
    // Set on fire by lava: keeps burning for a moment after climbing out.
    Float burnTimer = 0.0f;
    Float burnTick = 0.0f;
    // Grav Lifter: floating helplessly upward until this runs out, then slammed down. While the
    // slam is on its way `slamFrom` holds the height it started from (host only).
    Float floatTimer = 0.0f;
    Int16 floatBy = -1;
    Bool slamming = false;
    Float slamFrom = 0.0f;
    // Shrink Ray and Freeze Ray.
    Float shrinkTimer = 0.0f;
    Float freezeTimer = 0.0f;
    // Slipped on a banana peel: skidding helplessly on your back. Host: who left the peel.
    Float slipTimer = 0.0f;
    Int8 slipBy = -1;
    // Infected mode: hit by zombie vomit, you're slowed to a crawl.
    Float slowTimer = 0.0f;
    // Infected mode: a zombie (no guns; converts survivors by touch and vomits).
    Bool infected = false;
    // Singularity core damage ticks.
    Float coreTick = 0.0f;
    // Poultry Ray: a harmless chicken until this runs out.
    Float chickenTimer = 0.0f;
    // Rectifier: a firework until this runs out, then the fireworks go off. Host: who lit the fuse.
    Float rocketTimer = 0.0f;
    Int8 rocketBy = -1;
    // A finisher in progress, as the attacker (`finishVictim` set) or the victim (`finishBy` set):
    // seconds in (negative when none) and which finisher it is.
    Float finishTime = -1.0f;
    Int8 finishVictim = -1;
    Int8 finishBy = -1;
    UInt8 finishKind = 0;
    // Reloading `reloadWeapon`: seconds left (switching weapons cancels it).
    Float reloadTimer = 0.0f;
    WeaponId reloadWeapon = WeaponId::RIFLE;
    // Host only: how many reloads a remote client has asked for (it sends a running count).
    UInt8 reloadsSeen = 0;
    // Host only: the Gazer Eye fires this long after the trigger.
    Float chargeTimer = 0.0f;
    WeaponId chargeWeapon = WeaponId::RIFLE;
    // The power-up running, and how long it has left.
    PowerKind power = PowerKind::NONE;
    Float powerTimer = 0.0f;
    // Host only: Laser Eyes reloading, Meteor landings (how fast the player was falling at most since
    // leaving the ground) and contact kills.
    Float laserTimer = 0.0f;
    Float fallPeak = 0.0f;
    // Playing the Maw: holding the sprint key (while moving) and the stamina it burns, 0 to 1.
    // Run dry and it has to recover to MAW_STAMINA_RESTART before sprinting again.
    Bool sprintHeld = false;
    Float stamina = 1.0f;
    Bool exhausted = false;
    // Melee: cooldown, and time since the last swing started (for the animation).
    Float meleeCooldown = 0.0f;
    Float meleeTime = 10.0f;
    // Bumped whenever the host moves the player (Switcheroo), so the owning client takes the new
    // position and the host ignores state the client sent from before the move.
    UInt8 warpCount = 0;
    // The emote being acted out and how long it has been playing.
    Emote emote = Emote::NONE;
    Float emoteTime = 0.0f;
    BotBrain brain;
    FVec3 renderPosition;
    Float renderYaw = 0.0f;
    Float renderPitch = 0.0f;
    Float walkPhase = 0.0f;
    Float fireFlash = 0.0f;
};

struct Projectile
{
    UInt16 id = 0;
    UInt8 owner = 0;
    ProjectileKind kind = ProjectileKind::NOVA;
    FVec3 position;
    FVec3 velocity;
    Float life = 0.0f;
    Float age = 0.0f;
    UInt8 bounces = 0;
    // Grenades come to rest; mines stick where they land.
    Bool resting = false;
    // Mines arm a moment after they land.
    Bool armed = false;
    // Set when a nearby blast sets this off; it bursts on the next tick.
    Bool detonate = false;
    // Host only: an anvil's mark, the player it drifts after while it falls (-1 for none).
    Int8 target = -1;
};

struct Pickup
{
    PickupKind kind = PickupKind::HEALTH;
    FVec3 position;
    Bool available = true;
    Float respawnTimer = 0.0f;
};

enum class EventType : UInt8
{
    KILL,
    SHOT,
    EXPLOSION,
    IMPULSE,
    PICKUP,
    HIT,
    SPAWN,
    MATCH_END,
    MATCH_START,
    // a = thrower, b = 0 for a grenade, 1 for a mine
    THROW,
    BOUNCE,
    MINE_ARMED,
    // b = HazardAction, c = hazard index, a = player involved (or 255)
    HAZARD,
    // a = player, b = Emote
    EMOTE,
    // a = victim, b = attacker: the victim starts dancing
    DANCE,
    // a = player, p0 = origin, p1 = direction: a melee swing
    MELEE,
    // A melee hit starts a finisher: a = attacker, b = victim, c = FinisherId; p0 and p1 are where
    // they stand. 255 in b ends one early (a = either of them), as when one of them leaves.
    FINISH,
    // a = victim, b = attacker, c = StatusKind: a status effect starts
    STATUS,
    // a = shooter, b = target: they swapped places; p0 and p1 are the two positions
    SWAP,
    // a = monster id (or hazard index for the Maw), b = MonsterAction, c = MonsterKind;
    // p0 = where, p1 = a second point (a ray's end)
    MONSTER,
    // Laser Eyes fired: a = shooter, b = victim (255 for none or a monster), p0 = eyes, p1 = where it hit
    LASER,
    // a = player, b = PowerKind: a power-up started
    POWER,
    // b = PickupKind, c = DropAction, p0 = where the crate lands
    DROP,
    // A charged monster gun goes off: a = player, b = WeaponId, p0 = from, p1 = to
    RELEASE,
    // a = player, b = 0 for a Titan stomp, 1 for a Rampage hit, 2 swallowed whole; p0 = where
    CONTACT,
    // Slipped on a banana: a = player, b = who left the peel, p0 = where, p1 = skid direction
    SLIP,
    // Infected mode: a = the new zombie, b = who infected them (255: patient zero), p0 = where
    INFECT,
    // A zombie vomits: a = player, p0 = mouth, p1 = direction
    VOMIT,
    // Infected mode round over: a = 1 if the survivors held out, 0 if everyone was infected
    ROUND
};

enum class StatusKind : UInt8
{
    FLOAT,
    SHRINK,
    FREEZE,
    SLAM,
    CHICKEN,
    // Rectified: about to blast off like a firework.
    ROCKET
};

enum class MonsterKind : UInt8
{
    MAW,
    // A floating eyeball that charges up and fires a death ray.
    GAZER,
    // A little walking bomb that runs at people and blows up. They come in packs.
    BOOMER,
    // A giant jelly cube that leaps at people and crushes them.
    THUMPER,
    COUNT
};

enum class MonsterAction : UInt8
{
    ARRIVE_GATE,
    ARRIVE_POOF,
    LEAVE_GATE,
    LEAVE_POOF,
    // Starts charging an attack (Gazer ray, Boomer fuse, Thumper crouch).
    WINDUP,
    // The attack itself: the Gazer fires (p1 = ray end), the Thumper leaps.
    ATTACK,
    // The Thumper lands.
    LAND,
    DIE
};

enum class MonsterPhase : UInt8
{
    ARRIVING,
    ACTIVE,
    LEAVING
};

enum class DropAction : UInt8
{
    FALLING,
    LANDED,
    EXPIRED
};

struct Monster
{
    UInt8 id = 0;
    MonsterKind kind = MonsterKind::GAZER;
    MonsterPhase phase = MonsterPhase::ARRIVING;
    // Arrives or leaves through a gate in the floor (otherwise in a puff of smoke).
    Bool gate = true;
    Float phaseTime = 0.0f;
    MoveState move;
    Float yaw = 0.0f;
    // Charging an attack: seconds since the windup started (0 when not charging).
    Float windup = 0.0f;
    // Where the Gazer's ray is aimed.
    FVec3 aim;
    // Host only.
    Int16 health = 100;
    Float lifeLeft = 30.0f;
    int target = -1;
    Float attackTimer = 2.0f;
    FVec3 goal;
    Float goalTimer = 0.0f;
    Float stuckTimer = 0.0f;
    Bool airborne = false;
    // Killed or gone; removed on the next step.
    Bool dead = false;
    // Drawing.
    FVec3 renderPosition;
    Float renderYaw = 0.0f;
};

// A crate dropped from the sky holding a gun or a power-up.
struct Drop
{
    UInt16 id = 0;
    PickupKind kind = PickupKind::WEAPON_BEES;
    // Where it lands, and how high above that it starts falling from.
    FVec3 landing;
    Float sky = 20.0f;
    Float age = 0.0f;
    Bool landed = false;
};

enum class HazardAction : UInt8
{
    SPIKES_FIRE,
    MAW_WINDUP,
    MAW_BITE,
    LAVA_BURN
};

enum class MawState : UInt8
{
    IDLE,
    WINDUP,
    COOLDOWN
};

// What a hazard is doing right now. Spikes run on the shared hazard clock; maws are driven by
// the host and mirrored on clients through HAZARD events.
struct HazardState
{
    MawState maw = MawState::IDLE;
    Float timer = 0.0f;
    // Maw: where its head is (on the floor) and which way it faces; sent in every snapshot.
    FVec3 position;
    Float yaw = 0.0f;
    // Host only: the route it follows, who it hunts, and how it checks for being stuck.
    std::vector<int> path;
    size_t pathIndex = 0;
    int hunting = -1;
    // It loses interest in a prey it can't catch, and ignores them for a while.
    Float huntTime = 0.0f;
    int ignoring = -1;
    Float ignoreTimer = 0.0f;
    Float stuckTimer = 0.0f;
    FVec3 stuckAnchor;
    // While detouring around an obstacle it holds this heading instead of aiming at its target.
    Float detourTimer = 0.0f;
    Float detourYaw = 0.0f;
    // The Maw comes and goes: arriving, active, leaving, or away (gone for a while).
    MonsterPhase phase = MonsterPhase::ACTIVE;
    Bool gate = true;
    Bool away = false;
    Float phaseTime = 0.0f;
    // Host only: time until it leaves (or, while away, comes back).
    Float stayTimer = 40.0f;
    // Killable: health, and while enraged it charges `rageTarget` (whoever hurt it last).
    Int16 health = MAW_HEALTH;
    Float rageTimer = 0.0f;
    int rageTarget = -1;
    // Host: where the body's segments lie (head first, MAW_SEGMENT_SPACING apart), for hits.
    std::vector<FVec3> body;
    // Drawing: a smoothed head and the trail the body follows.
    FVec3 renderPosition;
    Float renderYaw = 0.0f;
    std::vector<FVec3> trail;
    // Spikes: who was already hit this cycle, and which cycle that was.
    UInt32 hitMask = 0;
    int cycle = -1;
};

struct GameEvent
{
    UInt16 sequence = 0;
    EventType type = EventType::SHOT;
    UInt8 a = 0;
    UInt8 b = 0;
    UInt8 c = 0;
    FVec3 p0;
    FVec3 p1;
    Float time = 0.0f;
};

enum class MatchPhase : UInt8
{
    PLAYING,
    ENDED
};

// Free-for-all deathmatch, or Infected: one player turns into a zombie who converts the
// survivors by touch; survivors win by lasting out the round.
enum class GameMode : UInt8
{
    FREE_FOR_ALL,
    INFECTED,
    COUNT
};

constexpr int GAME_MODE_COUNT = static_cast<int>(GameMode::COUNT);

[[nodiscard]]
const Char *GameModeName(GameMode mode);
[[nodiscard]]
const Char *GameModeDescription(GameMode mode);

constexpr Float INFECTED_ROUND_SECONDS = 240.0f;
// Until patient zero turns, everyone is a survivor.
constexpr Float OUTBREAK_DELAY = 8.0f;
constexpr Int16 INFECTED_HEALTH = 150;
constexpr Float INFECTED_SPEED = 1.15f;
constexpr Float INFECT_REACH = 1.25f;
constexpr Float ZOMBIE_RESPAWN = 4.0f;
// How long the jumpscare plays when a zombie catches you.
constexpr Float JUMPSCARE_SECONDS = 1.1f;
constexpr Float VOMIT_COOLDOWN = 2.5f;
constexpr Float VOMIT_SPEED = 21.0f;
constexpr Float VOMIT_RADIUS = 3.5f;
constexpr Float VOMIT_SLOW_SECONDS = 2.0f;

struct MatchSettings
{
    GameMode mode = GameMode::FREE_FOR_ALL;
    Int16 fragLimit = 15;
    Float timeLimitSeconds = 480.0f;
    int botCount = 4;
    Float botSkill = 0.3f;
    ArenaId arena = ArenaId::BASTION;
};

struct MatchState
{
    MatchPhase phase = MatchPhase::PLAYING;
    Float timeRemaining = 480.0f;
    Float endTimer = 0.0f;
    int winner = -1;
    // Infected: seconds until patient zero turns, and how the last round ended.
    Float outbreakTimer = OUTBREAK_DELAY;
    Bool survivorsWon = false;
};

struct FireRequest
{
    Bool fire = false;
    Bool throwGrenade = false;
    Bool placeMine = false;
    Bool melee = false;
    Bool reload = false;
    FVec3 origin;
    FVec3 direction;
    // Unspread view direction for grenades and mines.
    FVec3 throwDirection;
};

class World final
{
  public:
    void Initialize(const MatchSettings &settings);

    int AddPlayer(const std::string &player_name, PlayerControl control, int peer);
    void RemovePlayer(int player_id);
    [[nodiscard]]
    int CountPlayers(PlayerControl control) const;
    [[nodiscard]]
    int FindPlayerByPeer(int peer) const;

    void HostTick(Float delta_seconds, const MoveInput &local_input, const FireRequest &local_fire);

    // `pellet_seed` picks the Scattergun's pellet pattern.
    void HostFire(int player_id, const FVec3 &origin, const FVec3 &direction, UInt32 pellet_seed = 0);
    // Throws a grenade or drops a mine if the player has one and the throw cooldown allows it.
    Bool HostThrow(int player_id, Bool mine, const FVec3 &origin, const FVec3 &direction);
    [[nodiscard]]
    Bool CanThrow(const Player &player, Bool mine) const;
    void HostRespawn(int player_id);
    // Starts an emote (or stops one, with Emote::NONE) if the player is free to.
    void HostEmote(int player_id, Emote emote);
    [[nodiscard]]
    Bool CanEmote(const Player &player) const;
    [[nodiscard]]
    Bool CanMelee(const Player &player) const;
    // Swings the melee blade: kills the first player in reach. True if it swung.
    Bool HostMelee(int player_id, const FVec3 &origin, const FVec3 &direction);
    // The player in melee reach of `origin` along `direction` (within `range`), or -1.
    [[nodiscard]]
    int MeleeTarget(int attacker, const FVec3 &origin, const FVec3 &direction, Float range = MELEE_RANGE) const;
    // Seconds since a Rectifier victim took off (only meaningful while `rocketTimer` runs).
    [[nodiscard]]
    static Float RocketAge(const Player &player)
    {
        return ROCKET_SECONDS - player.rocketTimer;
    }
    // In a finisher, either end of it: locked into the animation.
    [[nodiscard]]
    static Bool Finishing(const Player &player)
    {
        return player.finishTime >= 0.0f;
    }
    // Can't be hurt, killed, knocked about or given a status: the attacker in a finisher (and the
    // victim, who's spoken for).
    [[nodiscard]]
    static Bool Untouchable(const Player &player)
    {
        return Finishing(player);
    }
    // Clears a finisher on both players (when one of them leaves or dies some other way).
    void EndFinisher(int player_id);
    // Can't move, fire or act: dancing or frozen.
    [[nodiscard]]
    static Bool Helpless(const Player &player);
    // Bends a player's movement input to their status: frozen, floating, pulled by black holes.
    [[nodiscard]]
    MoveInput StatusMove(const Player &player, const MoveInput &input) const;
    // Where a player sees and shoots from (low down when shrunk).
    [[nodiscard]]
    static FVec3 PlayerEye(const Player &player);
    // The box shots hit: smaller when shrunk.
    [[nodiscard]]
    static primitive::AxisAlignedBox HitBounds(const Player &player);
    // Counts down status timers that both the host and clients track.
    static void StepStatusTimers(Player &player, Float delta_seconds);
    // Starts reloading the weapon in hand (R, or automatically when it runs dry). False if it's
    // already full or reloading.
    static Bool StartReload(Player &player);
    // The player a Dubstep beam from `origin` along `direction` locks onto, or -1.
    [[nodiscard]]
    int DubstepTarget(int shooter, const FVec3 &origin, const FVec3 &direction) const;
    // Advances `player`'s lock for one beam tick at `target`; true when the lock completes.
    Bool AdvanceLock(Player &player, int target) const;
    void RestartMatch();

    [[nodiscard]]
    Bool CanFire(const Player &player) const;
    void ConsumeShot(Player &player) const;
    [[nodiscard]]
    FVec3 ApplySpread(const Player &player, const FVec3 &direction, UInt32 seed) const;

    struct TraceResult
    {
        FVec3 end;
        int hitPlayer = -1;
        // Index into `monsters` when a monster is hit first.
        int hitMonster = -1;
        Bool headshot = false;
        FVec3 normal;
    };
    [[nodiscard]]
    TraceResult Trace(const FVec3 &origin, const FVec3 &direction, Float max_distance,
                      int ignore_player) const;

    // How far a monster has come through its gate (0 = not there, 1 = fully there).
    [[nodiscard]]
    static Float MonsterPresence(const Monster &monster);
    [[nodiscard]]
    static Float MawPresence(const HazardState &state);
    // Trace and blast targets numbered from here are Maws (hazard index added).
    static constexpr int MAW_TARGET = 1000;
    // Where a Maw can be hit: its head and the front of its body.
    static primitive::AxisAlignedBox MawBounds(const HazardState &state);
    // Every box a Maw can be hit in: the head, then the body segments from neck to tail.
    static std::vector<primitive::AxisAlignedBox> MawHitBoxes(const HazardState &state);
    // The nearest hit along a ray through any part of the Maw, if closer than `max_distance`.
    static Bool RayHitsMaw(const HazardState &state, const FVec3 &origin, const FVec3 &direction, Float max_distance,
                           Float &distance, FVec3 &normal);
    // How far `point` is from the nearest part of the Maw.
    static Float MawDistance(const HazardState &state, const FVec3 &point);
    // Host: the arena Maw's body follows its head.
    static void UpdateMawBody(HazardState &state);
    static Bool MawShootable(const HazardState &state);
    // The box shots hit.
    [[nodiscard]]
    static primitive::AxisAlignedBox MonsterBounds(const Monster &monster);
    // How high above its landing spot a crate is.
    [[nodiscard]]
    static Float DropHeight(const Drop &drop);
    // How high above `landing` a crate can start falling (under any ceiling).
    [[nodiscard]]
    Float DropSky(const FVec3 &landing) const;

    void EmitEvent(GameEvent event);
    std::vector<GameEvent> TakeNewEvents();

    Arena arena;
    MatchSettings settings;
    // Console switches (host only): bots stand still and do nothing, and the character every bot
    // plays as (a CharacterId; -1 for each its own).
    Bool botsPaused = false;
    Int8 botCharacter = -1;
    MatchState match;
    std::array<Player, MAX_PLAYERS> players;
    std::vector<Projectile> projectiles;
    std::vector<Pickup> pickups;
    std::vector<HazardState> hazardStates;
    std::vector<Monster> monsters;
    std::vector<Drop> drops;
    // Drives the spike traps; the host sends it to clients so traps fire in step everywhere.
    Float hazardClock = 0.0f;
    std::deque<GameEvent> eventLog;
    std::vector<GameEvent> newEvents;
    UInt16 nextEventSequence = 1;
    UInt16 nextProjectileId = 1;
    Float time = 0.0f;
    math::Random random;
    MoveEvents localMoveEvents;

    // Gives `player` what a pickup holds; false if they can't take it right now.
    Bool TryGivePickup(Player &player, PickupKind kind);
    void Damage(int victim, int attacker, Int16 amount, DamageSource source, Bool headshot);
    void Kill(int victim, int attacker, DamageSource source, Bool headshot);
    // A banana peel takes `victim`'s feet out from under them: they skid along `heading`.
    void Slip(int victim, int attacker, const FVec3 &heading);
    // Infected mode: zombies and survivors are teams; they can't hurt their own side.
    [[nodiscard]]
    Bool InfectedMode() const
    {
        return settings.mode == GameMode::INFECTED;
    }
    [[nodiscard]]
    Bool SameTeam(int a, int b) const;
    // Turns `victim` into a zombie where they stand (`by` gets the frag; -1 for patient zero).
    void Infect(int victim, int by);
    void StepInfected(Float delta_seconds);
    void EndInfectedRound(Bool survivors_won);

  private:
    void StepPlayers(Float delta_seconds, const MoveInput &local_input, const FireRequest &local_fire);
    void StepProjectiles(Float delta_seconds);
    void StepPickups(Float delta_seconds);
    void StepHazards(Float delta_seconds);
    // Hazard damage counts as a kill for whoever last hurt the victim, if that was recent.
    void HazardDamage(int victim, Int16 amount, DamageSource source);
    void StepMaw(size_t index, Float delta_seconds);
    // Players who climbed out of lava keep burning for a moment.
    void StepBurning(Float delta_seconds);
    // Floating, slams, shrink squashes and black-hole cores.
    void StepStatus(int player_id, Float delta_seconds);
    // Steers homing chickens (and bees) towards their prey.
    void SteerChicken(Projectile &projectile, Float delta_seconds) const;
    // Monsters, sky crates and power-ups (chaos.cpp).
    void StepChaos(Float delta_seconds);
    void StepMonsters(Float delta_seconds);
    void StepGazer(Monster &monster, Float delta_seconds);
    void StepBoomer(Monster &monster, Float delta_seconds);
    void StepThumper(Monster &monster, Float delta_seconds);
    void StepMawComings(size_t index, Float delta_seconds);
    void StepDrops(Float delta_seconds);
    void StepPower(int player_id, Float delta_seconds);
    void SpawnMonster(MonsterKind kind, const FVec3 &position, Bool gate);
    void MonsterLeave(Monster &monster, Bool gate);
    void EmitMonster(const Monster &monster, MonsterAction action, const FVec3 &p0, const FVec3 &p1 = FVec3{});
    // Hurts a monster; it dies (a Boomer goes off) when its health runs out.
    // `index` is a monster index, or MAW_TARGET plus a hazard index for a Maw.
    void DamageMonster(size_t index, int attacker, Int16 amount);
    void DamageMaw(size_t hazard, int attacker, Int16 amount);
    // Only one Maw at a time: no other arena Maw out and nobody playing the Maw.
    Bool MawSlotFree(size_t except_hazard) const;
    void SendMawAway(size_t hazard);
    // Monster guns.
    void ReleaseCharge(int player_id);
    void DropMonsterGun(MonsterKind kind, const FVec3 &position);
    // Leaves a pickup lying on the floor under `position` (a monster's gun, a dead Maw's power).
    void DropPickup(PickupKind kind, const FVec3 &position);
    int NearestEnemy(const FVec3 &from, int owner, Float range) const;
    void BlowUpBoomer(const Monster &monster, int attacker);
    // The closest living player `from` can see within `range`, or -1.
    [[nodiscard]]
    int MonsterPrey(const FVec3 &from, Float range, Float max_rise) const;
    // A random waypoint at least `clearance` from every living player (ground floor only if asked).
    [[nodiscard]]
    Bool RandomSpot(Float clearance, Bool ground_only, FVec3 &spot);
    // Kills by touch (Titan, Rampage, Glutton), Laser Eyes and Meteor landings.
    void ContactKill(int victim, int attacker, DamageSource source, UInt8 style);
    void StartStatus(int victim, int attacker, StatusKind kind);
    // Moves a player somewhere else (Switcheroo), keeping their client in step.
    void Warp(int player_id, const FVec3 &position, const FVec3 &velocity);
    // Whether a maw's head can be at `p`: on open floor, clear of walls, lava and spikes.
    [[nodiscard]]
    Bool MawCanStand(const FVec3 &p) const;
    void ResetHazards();

    // Ground-floor waypoints and their links, for the maws' routes.
    std::vector<std::vector<int>> groundLinks;
    Float monsterTimer = 6.0f;
    Float dropTimer = 4.0f;
    UInt8 nextMonsterId = 1;
    UInt16 nextDropId = 1;
    void StepMatch(Float delta_seconds);
    void Explode(const Projectile &projectile, const FVec3 &position);
    void StartDance(int victim, int attacker);
    // The dance is over: the dancer goes off like a bomb.
    void FinishDance(int dancer);
    // A Rectifier victim's flight is over: they burst into fireworks.
    void FinishRocket(int victim);
    // A melee hit landed: locks attacker and victim into the attacker's finisher.
    void StartFinisher(int attacker, int victim);
    // Runs finishers along (host): their deaths, the Rectifier launch.
    void StepFinisher(int attacker, Float delta_seconds);
    UInt16 SpawnProjectile(int owner, ProjectileKind kind, const FVec3 &position, const FVec3 &velocity, Float life);
    void ApplyImpulse(int player_id, const FVec3 &impulse);
    [[nodiscard]]
    FVec3 PickSpawn(int player_id, Float &yaw);
};

FVec3 PlayerColor(UInt8 color_index);
// Direction of one Scattergun pellet; pellet 0 flies straight.
FVec3 PelletDirection(const FVec3 &direction, UInt32 seed, int pellet, Float spread);
Float PickupRespawnTime(PickupKind kind);
const Char *PickupName(PickupKind kind);
} // namespace evo
