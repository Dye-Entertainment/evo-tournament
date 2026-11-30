// Chaos: monsters that come and go through gates, the Maw's comings and goings, crates that drop
// out of the sky with guns and power-ups in them, and the power-ups themselves.
#include "game/world.h"

namespace evo
{
namespace
{
constexpr UInt8 NO_PLAYER = 255;

// Gazer: a floating eyeball. It hovers near its prey, charges, and fires a death ray.
constexpr Float GAZER_SPEED = 5.5f;
constexpr Float GAZER_HOVER = 4.0f;
constexpr Float GAZER_CHARGE = 1.1f;
constexpr Float GAZER_RANGE = 34.0f;
constexpr Int16 GAZER_DAMAGE = 75;
constexpr Float GAZER_RADIUS = 0.75f;
// Boomer: a walking bomb. Runs at people, hisses, explodes.
constexpr Float BOOMER_FUSE = 0.6f;
constexpr Float BOOMER_TRIGGER = 2.5f;
// Thumper: a giant jelly. Crouches, leaps at its prey and crushes whoever it lands on.
constexpr Float THUMPER_CROUCH = 0.45f;
constexpr Float THUMPER_CRUSH = 2.4f;
constexpr Float THUMPER_SHOCK = 7.0f;
constexpr Float THUMPER_HALF = 1.1f;
// Laser Eyes: how often the beam fires and how far it reaches.
constexpr Float LASER_INTERVAL = 1.1f;
constexpr Float LASER_RANGE = 60.0f;
// A Meteor landing needs at least this much falling speed.
constexpr Float METEOR_MIN_FALL = 7.0f;
// Monster guns.
constexpr Float GAZE_RANGE_RAY = 80.0f;
// A Titan landing from a jump shakes the ground: everyone this close is flattened.
constexpr Float TITAN_QUAKE_RADIUS = 5.0f;
constexpr Float TITAN_QUAKE_FALL = 6.0f;

UInt8 ToEventPlayer(const int player_id)
{
    return player_id < 0 ? NO_PLAYER : static_cast<UInt8>(player_id);
}

Float ArriveSeconds(const Bool gate)
{
    return gate ? GATE_SECONDS : POOF_SECONDS;
}
} // namespace

Float PowerSeconds(const PowerKind kind)
{
    switch (kind)
    {
    case PowerKind::TITAN:
    case PowerKind::METEOR:
        return 18.0f;
    case PowerKind::RAMPAGE:
    case PowerKind::OVERKILL:
    case PowerKind::LASER:
    case PowerKind::GLUTTON:
    case PowerKind::MAW:
        return 15.0f;
    default:
        return 0.0f;
    }
}

const Char *PowerName(const PowerKind kind)
{
    switch (kind)
    {
    case PowerKind::TITAN:
        return "TITAN";
    case PowerKind::RAMPAGE:
        return "RAMPAGE";
    case PowerKind::OVERKILL:
        return "OVERKILL";
    case PowerKind::LASER:
        return "LASER EYES";
    case PowerKind::GLUTTON:
        return "GLUTTON";
    case PowerKind::METEOR:
        return "METEOR BOOTS";
    case PowerKind::MAW:
        return "THE MAW";
    default:
        return "";
    }
}

const Char *PowerHint(const PowerKind kind)
{
    switch (kind)
    {
    case PowerKind::TITAN:
        return "You're huge. Walk over people, or jump and land near them, to stomp them flat";
    case PowerKind::RAMPAGE:
        return "Run into people to splatter them";
    case PowerKind::OVERKILL:
        return "Every single hit is a kill shot";
    case PowerKind::LASER:
        return "A deadly beam fires from your eyes every second. Look at people";
    case PowerKind::GLUTTON:
        return "Everyone nearby gets pulled in and swallowed. Every meal heals";
    case PowerKind::METEOR:
        return "Jump high, land hard: the crater kills";
    case PowerKind::MAW:
        return "You ARE the Maw. Slither into people to eat them";
    default:
        return "";
    }
}

FVec3 PowerColor(const PowerKind kind)
{
    switch (kind)
    {
    case PowerKind::TITAN:
        return {1.0f, 0.8f, 0.25f};
    case PowerKind::RAMPAGE:
        return {1.0f, 0.18f, 0.12f};
    case PowerKind::OVERKILL:
        return {1.0f, 0.3f, 0.75f};
    case PowerKind::LASER:
        return {0.45f, 1.0f, 0.2f};
    case PowerKind::GLUTTON:
        return {0.65f, 0.25f, 1.0f};
    case PowerKind::METEOR:
        return {1.0f, 0.5f, 0.1f};
    case PowerKind::MAW:
        return {0.9f, 0.2f, 0.45f};
    default:
        return {1.0f, 1.0f, 1.0f};
    }
}

PowerKind PowerOf(const PickupKind kind)
{
    if (!IsPowerPickup(kind))
    {
        return PowerKind::NONE;
    }
    return static_cast<PowerKind>(static_cast<int>(kind) - static_cast<int>(PickupKind::POWER_TITAN) + 1);
}

Float World::MonsterPresence(const Monster &monster)
{
    if (monster.dead)
    {
        return 0.0f;
    }
    const Float t = math::Clamp(monster.phaseTime / ArriveSeconds(monster.gate), 0.0f, 1.0f);
    switch (monster.phase)
    {
    case MonsterPhase::ARRIVING:
        return t;
    case MonsterPhase::LEAVING:
        return 1.0f - t;
    default:
        return 1.0f;
    }
}

Float World::MawPresence(const HazardState &state)
{
    if (state.away)
    {
        return 0.0f;
    }
    const Float t = math::Clamp(state.phaseTime / ArriveSeconds(state.gate), 0.0f, 1.0f);
    switch (state.phase)
    {
    case MonsterPhase::ARRIVING:
        return t;
    case MonsterPhase::LEAVING:
        return 1.0f - t;
    default:
        return 1.0f;
    }
}

primitive::AxisAlignedBox World::MonsterBounds(const Monster &monster)
{
    const FVec3 p = monster.move.position;
    switch (monster.kind)
    {
    case MonsterKind::GAZER:
        return {p - FVec3{GAZER_RADIUS, GAZER_RADIUS, GAZER_RADIUS}, p + FVec3{GAZER_RADIUS, GAZER_RADIUS, GAZER_RADIUS}};
    case MonsterKind::THUMPER:
        return {p + FVec3{-THUMPER_HALF, 0.0f, -THUMPER_HALF}, p + FVec3{THUMPER_HALF, 2.0f * THUMPER_HALF, THUMPER_HALF}};
    default:
        return {p + FVec3{-0.45f, 0.0f, -0.45f}, p + FVec3{0.45f, 1.0f, 0.45f}};
    }
}

Float World::DropHeight(const Drop &drop)
{
    return std::max(0.0f, drop.sky - drop.age * DROP_FALL_SPEED);
}

Float World::DropSky(const FVec3 &landing) const
{
    RayHit ceiling;
    if (arena.RayCast(landing + FVec3{0.0f, 0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}, 30.0f, ceiling))
    {
        return std::max(0.0f, ceiling.distance - 1.0f);
    }
    return 30.0f;
}

int World::MonsterPrey(const FVec3 &from, const Float range, const Float max_rise) const
{
    int best = -1;
    Float best_distance = range;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (!player.active || !player.alive)
        {
            continue;
        }
        const FVec3 chest = player.move.position + FVec3{0.0f, 1.0f, 0.0f};
        const Float distance = math::GetLength(chest - from);
        if (distance >= best_distance || std::fabs(player.move.position.y - from.y) > max_rise ||
            !arena.HasLineOfSight(from, chest))
        {
            continue;
        }
        best = i;
        best_distance = distance;
    }
    return best;
}

Bool World::RandomSpot(const Float clearance, const Bool ground_only, FVec3 &spot)
{
    if (arena.waypoints.empty())
    {
        return false;
    }
    for (int attempt = 0; attempt < 24; ++attempt)
    {
        const FVec3 candidate =
            arena.waypoints[static_cast<size_t>(random.NextInt(0, static_cast<int>(arena.waypoints.size()) - 1))].position;
        if (ground_only && candidate.y > 0.6f)
        {
            continue;
        }
        Bool clear = true;
        for (const Player &player : players)
        {
            if (player.active && player.alive && math::GetLength(player.move.position - candidate) < clearance)
            {
                clear = false;
                break;
            }
        }
        if (clear)
        {
            spot = candidate;
            return true;
        }
    }
    return false;
}

void World::EmitMonster(const Monster &monster, const MonsterAction action, const FVec3 &p0, const FVec3 &p1)
{
    GameEvent event;
    event.type = EventType::MONSTER;
    event.a = monster.id;
    event.b = static_cast<UInt8>(action);
    event.c = static_cast<UInt8>(monster.kind);
    event.p0 = p0;
    event.p1 = p1;
    EmitEvent(event);
}

void World::SpawnMonster(const MonsterKind kind, const FVec3 &position, const Bool gate)
{
    if (static_cast<int>(monsters.size()) >= MAX_MONSTERS)
    {
        return;
    }
    Monster monster;
    monster.id = nextMonsterId++;
    if (nextMonsterId == 0)
    {
        nextMonsterId = 1;
    }
    monster.kind = kind;
    monster.gate = gate;
    monster.phase = MonsterPhase::ARRIVING;
    monster.move.position = position;
    monster.move.onGround = kind != MonsterKind::GAZER;
    monster.yaw = random.NextRange(-math::PI, math::PI);
    monster.goal = position;
    switch (kind)
    {
    case MonsterKind::GAZER:
    {
        // Hovers a few metres up, under any ceiling.
        Float lift = GAZER_HOVER;
        RayHit ceiling;
        if (arena.RayCast(position + FVec3{0.0f, 0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}, GAZER_HOVER + 1.5f, ceiling))
        {
            lift = std::max(1.2f, ceiling.distance - 0.6f);
        }
        monster.move.position = position + FVec3{0.0f, lift, 0.0f};
        monster.health = 90;
        monster.lifeLeft = random.NextRange(35.0f, 55.0f);
        monster.attackTimer = random.NextRange(1.0f, 2.0f);
        break;
    }
    case MonsterKind::BOOMER:
        monster.health = 30;
        monster.lifeLeft = random.NextRange(30.0f, 45.0f);
        break;
    case MonsterKind::THUMPER:
        monster.health = 260;
        monster.lifeLeft = random.NextRange(30.0f, 50.0f);
        monster.attackTimer = random.NextRange(0.6f, 1.2f);
        break;
    default:
        break;
    }
    monster.renderPosition = monster.move.position;
    monster.renderYaw = monster.yaw;
    monsters.push_back(monster);
    EmitMonster(monster, gate ? MonsterAction::ARRIVE_GATE : MonsterAction::ARRIVE_POOF, monster.move.position,
                position);
}

void World::MonsterLeave(Monster &monster, const Bool gate)
{
    monster.phase = MonsterPhase::LEAVING;
    monster.phaseTime = 0.0f;
    monster.gate = gate;
    monster.windup = 0.0f;
    EmitMonster(monster, gate ? MonsterAction::LEAVE_GATE : MonsterAction::LEAVE_POOF, monster.move.position);
}

int World::NearestEnemy(const FVec3 &from, const int owner, const Float range) const
{
    int best = -1;
    Float best_distance = range;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (i == owner || !player.active || !player.alive)
        {
            continue;
        }
        const FVec3 chest = player.move.position + FVec3{0.0f, 1.0f, 0.0f};
        const Float distance = math::GetLength(chest - from);
        if (distance < best_distance && arena.HasLineOfSight(from, chest))
        {
            best_distance = distance;
            best = i;
        }
    }
    return best;
}

void World::DropMonsterGun(const MonsterKind kind, const FVec3 &position)
{
    switch (kind)
    {
    case MonsterKind::GAZER:
        DropPickup(PickupKind::WEAPON_GAZE, position);
        break;
    case MonsterKind::BOOMER:
        DropPickup(PickupKind::WEAPON_BUDDY, position);
        break;
    case MonsterKind::THUMPER:
        DropPickup(PickupKind::WEAPON_JELLY, position);
        break;
    default:
        // A slain Maw leaves its power behind: whoever grabs it becomes the next Maw.
        DropPickup(PickupKind::POWER_MAW, position);
        break;
    }
}

void World::DropPickup(const PickupKind kind, const FVec3 &position)
{
    if (drops.size() >= 16)
    {
        return;
    }
    Drop drop;
    drop.id = nextDropId++;
    if (nextDropId == 0)
    {
        nextDropId = 1;
    }
    drop.kind = kind;
    // On the floor under where it died (Gazers float).
    drop.landing = position;
    RayHit floor;
    if (arena.RayCast(position + FVec3{0.0f, 0.5f, 0.0f}, {0.0f, -1.0f, 0.0f}, 40.0f, floor))
    {
        drop.landing.y = position.y + 0.5f - floor.distance;
    }
    drop.sky = 0.0f;
    drop.landed = true;
    drops.push_back(drop);
    GameEvent event;
    event.type = EventType::DROP;
    event.b = static_cast<UInt8>(drop.kind);
    event.c = static_cast<UInt8>(DropAction::LANDED);
    event.p0 = drop.landing;
    EmitEvent(event);
}

void World::ReleaseCharge(const int player_id)
{
    Player &player = players[player_id];
    if (!player.alive || player.chickenTimer > 0.0f || Helpless(player))
    {
        return;
    }
    const FVec3 eye = PlayerEye(player);
    const FVec3 aim = math::GetDirectionFromYawPitch(player.yaw, player.pitch);
    GameEvent event;
    event.type = EventType::RELEASE;
    event.a = static_cast<UInt8>(player_id);
    event.b = static_cast<UInt8>(player.chargeWeapon);
    event.p0 = eye;
    std::vector<int> victims;
    std::vector<int> monster_targets;
    if (player.chargeWeapon == WeaponId::GAZE)
    {
        // The ray stops at walls but goes straight through people and monsters.
        Float reach = GAZE_RANGE_RAY;
        RayHit wall;
        if (arena.RayCast(eye, aim, reach, wall))
        {
            reach = wall.distance;
        }
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            const Player &other = players[i];
            Float distance = 0.0f;
            FVec3 normal;
            if (i != player_id && other.active && other.alive &&
                primitive::IntersectRay(primitive::GetExpanded(HitBounds(other), FVec3{0.15f, 0.1f, 0.15f}), eye, aim, reach,
                                        distance, normal))
            {
                victims.push_back(i);
            }
        }
        for (size_t m = 0; m < monsters.size(); ++m)
        {
            Float distance = 0.0f;
            FVec3 normal;
            if (MonsterPresence(monsters[m]) > 0.5f &&
                primitive::IntersectRay(MonsterBounds(monsters[m]), eye, aim, reach, distance, normal))
            {
                monster_targets.push_back(monsters[m].id);
            }
        }
        for (size_t h = 0; h < hazardStates.size() && h < arena.hazards.size(); ++h)
        {
            Float distance = 0.0f;
            FVec3 normal;
            if (arena.hazards[h].kind == HazardKind::MAW && MawShootable(hazardStates[h]) &&
                RayHitsMaw(hazardStates[h], eye, aim, reach, distance, normal))
            {
                monster_targets.push_back(MAW_TARGET + static_cast<int>(h));
            }
        }
        event.p1 = eye + aim * reach;
    }
    EmitEvent(event);
    const DamageSource source = DamageSource::GAZE;
    for (const int victim : victims)
    {
        if (players[victim].alive)
        {
            Kill(victim, player_id, source, false);
        }
    }
    for (const int target : monster_targets)
    {
        if (target >= MAW_TARGET)
        {
            DamageMaw(static_cast<size_t>(target - MAW_TARGET), player_id, 250);
            continue;
        }
        for (size_t m = 0; m < monsters.size(); ++m)
        {
            if (monsters[m].id == target)
            {
                DamageMonster(m, player_id, 400);
                break;
            }
        }
    }
}

primitive::AxisAlignedBox World::MawBounds(const HazardState &state)
{
    const FVec3 center = state.position + ForwardXZ(state.yaw) * 0.2f + FVec3{0.0f, 1.2f, 0.0f};
    return primitive::AxisAlignedBox{center - FVec3{1.5f, 1.2f, 1.5f}, center + FVec3{1.5f, 1.3f, 1.5f}};
}

std::vector<primitive::AxisAlignedBox> World::MawHitBoxes(const HazardState &state)
{
    std::vector<primitive::AxisAlignedBox> boxes;
    boxes.push_back(MawBounds(state));
    // The body tapers from the neck to the tail like the drawn one (see DrawMaw); the first
    // segments sit inside the head box already.
    for (size_t i = 2; i < state.body.size(); ++i)
    {
        const Float t = static_cast<Float>(i) / static_cast<Float>(MAW_SEGMENTS - 1);
        const Float radius = std::max(0.3f, 0.95f - 0.65f * t);
        const FVec3 center = state.body[i] + FVec3{0.0f, radius * 0.85f, 0.0f};
        const FVec3 half{radius * 1.15f, radius * 1.0f, radius * 1.15f};
        boxes.push_back(primitive::AxisAlignedBox{center - half, center + half});
    }
    return boxes;
}

Bool World::RayHitsMaw(const HazardState &state, const FVec3 &origin, const FVec3 &direction, const Float max_distance,
                       Float &distance, FVec3 &normal)
{
    Bool hit = false;
    Float best = max_distance;
    for (const primitive::AxisAlignedBox &box : MawHitBoxes(state))
    {
        Float d = 0.0f;
        FVec3 n;
        if (primitive::IntersectRay(box, origin, direction, best, d, n) && d <= best)
        {
            best = d;
            normal = n;
            hit = true;
        }
    }
    distance = best;
    return hit;
}

Float World::MawDistance(const HazardState &state, const FVec3 &point)
{
    Float best = 1e9f;
    for (const primitive::AxisAlignedBox &box : MawHitBoxes(state))
    {
        const FVec3 closest{math::Clamp(point.x, box.min.x, box.max.x), math::Clamp(point.y, box.min.y, box.max.y),
                            math::Clamp(point.z, box.min.z, box.max.z)};
        best = std::min(best, math::GetLength(closest - point));
    }
    return best;
}

void World::UpdateMawBody(HazardState &state)
{
    // Stretched out straight behind the head when it (re)appears; afterwards each segment keeps
    // MAW_SEGMENT_SPACING behind the one in front, so the body follows the head's path.
    if (state.body.empty() || math::GetLength(state.body.front() - state.position) > 6.0f)
    {
        state.body.clear();
        const FVec3 back{-std::sin(state.yaw), 0.0f, -std::cos(state.yaw)};
        for (int i = 0; i < MAW_SEGMENTS; ++i)
        {
            state.body.push_back(state.position + back * (MAW_SEGMENT_SPACING * static_cast<Float>(i)));
        }
        return;
    }
    state.body.front() = state.position;
    for (size_t i = 1; i < state.body.size(); ++i)
    {
        const FVec3 to = state.body[i] - state.body[i - 1];
        const Float length = math::GetLength(to);
        if (length > MAW_SEGMENT_SPACING)
        {
            state.body[i] = state.body[i - 1] + to * (MAW_SEGMENT_SPACING / length);
        }
    }
}

Bool World::MawSlotFree(const size_t except_hazard) const
{
    for (size_t h = 0; h < hazardStates.size() && h < arena.hazards.size(); ++h)
    {
        if (h != except_hazard && arena.hazards[h].kind == HazardKind::MAW && !hazardStates[h].away)
        {
            return false;
        }
    }
    for (const Player &player : players)
    {
        if (player.active && player.alive && player.power == PowerKind::MAW)
        {
            return false;
        }
    }
    return true;
}

void World::SendMawAway(const size_t hazard)
{
    HazardState &state = hazardStates[hazard];
    if (state.away || state.phase == MonsterPhase::LEAVING)
    {
        return;
    }
    state.phase = MonsterPhase::LEAVING;
    state.phaseTime = 0.0f;
    state.hunting = -1;
    state.rageTimer = 0.0f;
    state.rageTarget = -1;
    state.maw = MawState::IDLE;
    state.gate = true;
    GameEvent event;
    event.type = EventType::MONSTER;
    event.a = static_cast<UInt8>(hazard);
    event.b = static_cast<UInt8>(MonsterAction::LEAVE_GATE);
    event.c = static_cast<UInt8>(MonsterKind::MAW);
    event.p0 = state.position;
    EmitEvent(event);
}

Bool World::MawShootable(const HazardState &state)
{
    return !state.away && state.health > 0 && MawPresence(state) > 0.5f;
}

void World::DamageMaw(const size_t hazard, const int attacker, const Int16 amount)
{
    if (hazard >= hazardStates.size() || amount <= 0)
    {
        return;
    }
    HazardState &state = hazardStates[hazard];
    if (!MawShootable(state))
    {
        return;
    }
    state.health = static_cast<Int16>(state.health - amount);
    if (attacker >= 0 && attacker < MAX_PLAYERS)
    {
        // A hit marker for the shooter (no player was hit, so `b` names nobody) and a spray of gore.
        GameEvent hit;
        hit.type = EventType::HIT;
        hit.a = static_cast<UInt8>(attacker);
        hit.b = 254;
        hit.c = static_cast<UInt8>(std::min<int>(amount, 255));
        hit.p0 = state.position + FVec3{0.0f, 1.4f, 0.0f};
        hit.p1 = players[attacker].move.position;
        EmitEvent(hit);
    }
    // Furious: it goes after whoever hurt it last, twice as fast.
    if (attacker >= 0 && attacker < MAX_PLAYERS && players[attacker].alive)
    {
        if (state.rageTimer <= 0.0f || state.rageTarget != attacker)
        {
            GameEvent event;
            event.type = EventType::MONSTER;
            event.a = static_cast<UInt8>(hazard);
            event.b = static_cast<UInt8>(MonsterAction::WINDUP);
            event.c = static_cast<UInt8>(MonsterKind::MAW);
            event.p0 = state.position;
            event.p1 = players[attacker].move.position;
            EmitEvent(event);
        }
        state.rageTarget = attacker;
        state.rageTimer = MAW_RAGE_SECONDS;
        state.hunting = attacker;
        state.huntTime = 0.0f;
        state.ignoring = -1;
    }
    if (state.health > 0)
    {
        return;
    }
    // Slain. It drops away and a fresh one turns up a while later.
    GameEvent event;
    event.type = EventType::MONSTER;
    event.a = static_cast<UInt8>(hazard);
    event.b = static_cast<UInt8>(MonsterAction::DIE);
    event.c = static_cast<UInt8>(MonsterKind::MAW);
    event.p0 = state.position + FVec3{0.0f, 1.0f, 0.0f};
    EmitEvent(event);
    DropMonsterGun(MonsterKind::MAW, state.position);
    state.away = true;
    state.phase = MonsterPhase::LEAVING;
    state.hunting = -1;
    state.rageTimer = 0.0f;
    state.rageTarget = -1;
    state.maw = MawState::IDLE;
    state.stayTimer = random.NextRange(25.0f, 40.0f);
}

void World::DamageMonster(const size_t index, const int attacker, const Int16 amount)
{
    if (index >= static_cast<size_t>(MAW_TARGET))
    {
        DamageMaw(index - static_cast<size_t>(MAW_TARGET), attacker, amount);
        return;
    }
    if (index >= monsters.size())
    {
        return;
    }
    Monster &monster = monsters[index];
    if (monster.dead || amount <= 0)
    {
        return;
    }
    monster.health = static_cast<Int16>(monster.health - amount);
    // Getting hurt makes it angry at whoever did it.
    if (attacker >= 0 && attacker < MAX_PLAYERS && players[attacker].alive)
    {
        monster.target = attacker;
    }
    if (monster.health > 0)
    {
        return;
    }
    monster.dead = true;
    EmitMonster(monster, MonsterAction::DIE, monster.move.position, FVec3{});
    // Killed, not just gone: it leaves its gun behind.
    DropMonsterGun(monster.kind, monster.move.position);
    if (monster.kind == MonsterKind::BOOMER)
    {
        BlowUpBoomer(monster, attacker);
    }
}

void World::BlowUpBoomer(const Monster &monster, const int attacker)
{
    Projectile blast;
    blast.owner = ToEventPlayer(attacker);
    blast.kind = ProjectileKind::BOOMER;
    blast.id = 0;
    Explode(blast, monster.move.position + FVec3{0.0f, 0.5f, 0.0f});
}

void World::ContactKill(const int victim, const int attacker, const DamageSource source, const UInt8 style)
{
    GameEvent event;
    event.type = EventType::CONTACT;
    event.a = ToEventPlayer(attacker);
    event.b = style;
    event.c = static_cast<UInt8>(victim);
    event.p0 = players[victim].move.position;
    EmitEvent(event);
    Kill(victim, attacker, source, false);
}

void World::StepChaos(const Float delta_seconds)
{
    if (match.phase == MatchPhase::PLAYING)
    {
        monsterTimer -= delta_seconds;
        if (monsterTimer <= 0.0f)
        {
            monsterTimer = random.NextRange(7.0f, 14.0f);
            int live = 0;
            int people = 0;
            for (const Monster &monster : monsters)
            {
                live += monster.dead ? 0 : 1;
            }
            for (const Player &player : players)
            {
                people += player.active ? 1 : 0;
            }
            const int cap = std::min(MAX_MONSTERS - 2, 2 + people / 3);
            FVec3 spot;
            if (live < cap && RandomSpot(9.0f, false, spot))
            {
                const Float roll = random.NextUnit();
                const MonsterKind kind = roll < 0.36f   ? MonsterKind::GAZER
                                         : roll < 0.7f ? MonsterKind::BOOMER
                                                        : MonsterKind::THUMPER;
                const Bool gate = random.NextUnit() < 0.65f;
                if (kind == MonsterKind::BOOMER)
                {
                    // They come in packs, spilling out of one gate.
                    for (int k = 0; k < 3; ++k)
                    {
                        const Float angle = static_cast<Float>(k) * 2.094f;
                        FVec3 at = spot + FVec3{std::sin(angle), 0.0f, std::cos(angle)} * 1.1f;
                        if (arena.IsBlocked(PlayerBounds(at + FVec3{0.0f, 0.05f, 0.0f})))
                        {
                            at = spot;
                        }
                        SpawnMonster(kind, at, gate);
                    }
                }
                else
                {
                    SpawnMonster(kind, spot, gate);
                }
            }
        }
    }
    StepMonsters(delta_seconds);
    StepDrops(delta_seconds);
}

void World::StepMonsters(const Float delta_seconds)
{
    monsters.erase(std::remove_if(monsters.begin(), monsters.end(), [](const Monster &monster) { return monster.dead; }),
                   monsters.end());
    for (size_t index = 0; index < monsters.size(); ++index)
    {
        Monster &monster = monsters[index];
        if (monster.dead)
        {
            continue;
        }
        monster.phaseTime += delta_seconds;
        if (monster.phase == MonsterPhase::ARRIVING)
        {
            if (monster.phaseTime >= ArriveSeconds(monster.gate))
            {
                monster.phase = MonsterPhase::ACTIVE;
                monster.phaseTime = 0.0f;
            }
            continue;
        }
        if (monster.phase == MonsterPhase::LEAVING)
        {
            if (monster.phaseTime >= ArriveSeconds(monster.gate))
            {
                monster.dead = true;
            }
            continue;
        }
        monster.lifeLeft -= delta_seconds;
        if (monster.lifeLeft <= 0.0f && monster.windup <= 0.0f && !monster.airborne)
        {
            MonsterLeave(monster, random.NextUnit() < 0.6f);
            continue;
        }
        if (monster.target >= 0 && (!players[monster.target].active || !players[monster.target].alive))
        {
            monster.target = -1;
        }
        switch (monster.kind)
        {
        case MonsterKind::GAZER:
            StepGazer(monster, delta_seconds);
            break;
        case MonsterKind::BOOMER:
            StepBoomer(monster, delta_seconds);
            break;
        case MonsterKind::THUMPER:
            StepThumper(monster, delta_seconds);
            break;
        default:
            break;
        }
        // StepGazer and friends may have hurt other monsters, but never add or remove any.
        Monster &after = monsters[index];
        if (!after.dead && after.move.position.y < -15.0f)
        {
            after.dead = true;
        }
    }
}

void World::StepGazer(Monster &monster, const Float delta_seconds)
{
    const FVec3 eye = monster.move.position;
    const int prey = MonsterPrey(eye, GAZER_RANGE, 30.0f);
    if (prey >= 0)
    {
        monster.target = prey;
    }
    const Bool has_target = monster.target >= 0;
    const FVec3 chest = has_target ? players[monster.target].move.position + FVec3{0.0f, 1.0f, 0.0f} : FVec3{};

    // Charging: hang still, track the prey (slowly, so it can be dodged), then fire.
    if (monster.windup > 0.0f)
    {
        monster.windup += delta_seconds;
        if (has_target)
        {
            monster.aim = math::GetLerp(monster.aim, chest, std::min(1.0f, 2.2f * delta_seconds));
        }
        if (monster.windup >= GAZER_CHARGE)
        {
            monster.windup = 0.0f;
            monster.attackTimer = random.NextRange(2.0f, 3.4f);
            const FVec3 direction = math::GetNormalized(monster.aim - eye + FVec3{0.0f, 0.0001f, 0.0f});
            const TraceResult trace = Trace(eye + direction * (GAZER_RADIUS + 0.2f), direction, 70.0f, -1);
            EmitMonster(monster, MonsterAction::ATTACK, eye, trace.end);
            if (trace.hitPlayer >= 0)
            {
                ApplyImpulse(trace.hitPlayer, direction * 10.0f);
                HazardDamage(trace.hitPlayer, GAZER_DAMAGE, DamageSource::GAZER);
            }
            else if (trace.hitMonster >= 0)
            {
                DamageMonster(static_cast<size_t>(trace.hitMonster), -1, GAZER_DAMAGE);
            }
        }
        return;
    }
    monster.attackTimer -= delta_seconds;
    if (has_target && monster.attackTimer <= 0.0f && arena.HasLineOfSight(eye, chest) &&
        math::GetLength(chest - eye) < GAZER_RANGE)
    {
        monster.windup = 0.001f;
        monster.aim = chest;
        EmitMonster(monster, MonsterAction::WINDUP, eye, chest);
        return;
    }

    // Drift: keep some distance from the prey and hover above it; otherwise wander.
    monster.goalTimer -= delta_seconds;
    FVec3 goal = monster.goal;
    if (has_target)
    {
        FVec3 away = eye - chest;
        away.y = 0.0f;
        const Float length = LengthXZ(away);
        away = length > 0.1f ? away * (1.0f / length) : FVec3{1.0f, 0.0f, 0.0f};
        goal = chest + away * 9.0f + FVec3{0.0f, 3.5f, 0.0f};
    }
    else if (monster.goalTimer <= 0.0f || math::GetLength(goal - eye) < 1.5f)
    {
        FVec3 spot;
        if (RandomSpot(0.0f, false, spot))
        {
            monster.goal = spot + FVec3{0.0f, GAZER_HOVER, 0.0f};
        }
        monster.goalTimer = random.NextRange(5.0f, 9.0f);
        goal = monster.goal;
    }
    FVec3 to = goal - eye;
    const Float length = math::GetLength(to);
    if (length > 0.2f)
    {
        const FVec3 step = to * (std::min(length, GAZER_SPEED * delta_seconds) / length);
        // Slide along whatever is in the way, one axis at a time.
        const Float r = GAZER_RADIUS * 0.85f;
        for (int axis = 0; axis < 3; ++axis)
        {
            FVec3 next = monster.move.position;
            const Float amount = axis == 0 ? step.x : axis == 1 ? step.y : step.z;
            (axis == 0 ? next.x : axis == 1 ? next.y : next.z) += amount;
            if (!arena.IsBlocked({next - FVec3{r, r, r}, next + FVec3{r, r, r}}))
            {
                monster.move.position = next;
            }
        }
    }
    const FVec3 look = has_target ? chest - eye : to;
    if (LengthXZ(look) > 0.1f)
    {
        const Float desired = std::atan2(look.x, look.z);
        const Float turn = math::GetWrappedAngle(desired - monster.yaw);
        monster.yaw = math::GetWrappedAngle(monster.yaw + math::Clamp(turn, -3.0f * delta_seconds, 3.0f * delta_seconds));
    }
    monster.aim = has_target ? chest : eye + FVec3{std::sin(monster.yaw), -0.3f, std::cos(monster.yaw)} * 5.0f;
}

void World::StepBoomer(Monster &monster, const Float delta_seconds)
{
    const FVec3 feet = monster.move.position;
    if (monster.windup > 0.0f)
    {
        // The fuse is lit: stand there, swelling, until it goes off.
        monster.windup += delta_seconds;
        MoveEvents events;
        StepMovement(monster.move, MoveInput{}, delta_seconds, arena, events);
        if (monster.windup >= BOOMER_FUSE)
        {
            monster.dead = true;
            EmitMonster(monster, MonsterAction::DIE, monster.move.position, FVec3{});
            BlowUpBoomer(monster, -1);
        }
        return;
    }
    const int prey = MonsterPrey(feet + FVec3{0.0f, 0.8f, 0.0f}, 40.0f, 6.0f);
    if (prey >= 0)
    {
        monster.target = prey;
    }
    FVec3 goal = monster.goal;
    if (monster.target >= 0)
    {
        goal = players[monster.target].move.position;
        if (math::GetLength(goal - feet) < BOOMER_TRIGGER)
        {
            monster.windup = 0.001f;
            EmitMonster(monster, MonsterAction::WINDUP, feet);
            return;
        }
    }
    else
    {
        monster.goalTimer -= delta_seconds;
        if (monster.goalTimer <= 0.0f || LengthXZ(goal - feet) < 1.5f)
        {
            FVec3 spot;
            if (RandomSpot(0.0f, false, spot))
            {
                monster.goal = spot;
            }
            monster.goalTimer = random.NextRange(4.0f, 8.0f);
            goal = monster.goal;
        }
    }
    MoveInput input;
    input.yaw = std::atan2(goal.x - feet.x, goal.z - feet.z);
    input.forward = 1.0f;
    input.speedScale = 0.82f;
    // Hop over whatever it runs into.
    monster.stuckTimer += delta_seconds;
    if (LengthXZ(monster.move.velocity) > 3.0f)
    {
        monster.stuckTimer = 0.0f;
    }
    if (monster.stuckTimer > 0.4f && monster.move.onGround)
    {
        input.jump = true;
        monster.stuckTimer = random.NextRange(-0.3f, 0.0f);
        if (monster.target < 0)
        {
            monster.goalTimer = 0.0f;
        }
    }
    MoveEvents events;
    StepMovement(monster.move, input, delta_seconds, arena, events);
    monster.yaw = input.yaw;
}

void World::StepThumper(Monster &monster, const Float delta_seconds)
{
    MoveEvents events;
    StepMovement(monster.move, MoveInput{}, delta_seconds, arena, events);
    const FVec3 feet = monster.move.position;
    if (monster.airborne)
    {
        if (!monster.move.onGround)
        {
            return;
        }
        // Landed: crush whoever is underneath, shove everyone around.
        monster.airborne = false;
        monster.attackTimer = random.NextRange(0.9f, 1.7f);
        EmitMonster(monster, MonsterAction::LAND, feet);
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            const Player &player = players[i];
            if (!player.active || !player.alive)
            {
                continue;
            }
            const FVec3 offset = player.move.position - feet;
            const Float flat = LengthXZ(offset);
            if (flat < THUMPER_CRUSH && offset.y > -1.0f && offset.y < 2.8f)
            {
                HazardDamage(i, 500, DamageSource::THUMPER);
                continue;
            }
            const Float distance = math::GetLength(offset);
            if (distance < THUMPER_SHOCK && std::fabs(offset.y) < 2.5f)
            {
                const Float strength = 1.0f - distance / THUMPER_SHOCK;
                const FVec3 out = flat > 0.1f ? FVec3{offset.x / flat, 0.0f, offset.z / flat} : FVec3{1.0f, 0.0f, 0.0f};
                ApplyImpulse(i, out * (12.0f * strength) + FVec3{0.0f, 6.0f * strength, 0.0f});
                HazardDamage(i, static_cast<Int16>(20.0f * strength), DamageSource::THUMPER);
            }
        }
        return;
    }
    if (!monster.move.onGround)
    {
        return;
    }
    if (monster.windup > 0.0f)
    {
        monster.windup += delta_seconds;
        if (monster.windup < THUMPER_CROUCH)
        {
            return;
        }
        // Leap: an arc that comes down on the goal (where the prey is heading).
        monster.windup = 0.0f;
        FVec3 to = monster.goal - feet;
        Float flat = LengthXZ(to);
        const FVec3 direction = flat > 0.1f ? FVec3{to.x / flat, 0.0f, to.z / flat} : ForwardXZ(monster.yaw);
        flat = std::min(flat, 16.0f);
        const Float rise = math::Clamp(to.y, -6.0f, 7.0f);
        const Float flight = math::Clamp(0.55f + flat / 22.0f, 0.7f, 1.25f);
        monster.move.velocity = direction * (flat / flight) +
                                FVec3{0.0f, (rise + 0.5f * PLAYER_GRAVITY * flight * flight) / flight, 0.0f};
        monster.move.onGround = false;
        monster.airborne = true;
        monster.yaw = std::atan2(direction.x, direction.z);
        EmitMonster(monster, MonsterAction::ATTACK, feet);
        return;
    }
    monster.attackTimer -= delta_seconds;
    if (monster.attackTimer > 0.0f)
    {
        return;
    }
    const int prey = MonsterPrey(feet + FVec3{0.0f, 1.5f, 0.0f}, 36.0f, 12.0f);
    if (prey >= 0)
    {
        monster.target = prey;
    }
    if (monster.target >= 0)
    {
        const Player &player = players[monster.target];
        FVec3 lead = player.move.velocity * 0.5f;
        lead.y = 0.0f;
        monster.goal = player.move.position + lead;
    }
    else
    {
        // Bounce around aimlessly.
        FVec3 spot;
        monster.goal = RandomSpot(0.0f, false, spot) && math::GetLength(spot - feet) < 25.0f
                           ? spot
                           : feet + ForwardXZ(random.NextRange(-math::PI, math::PI)) * 5.0f;
    }
    monster.windup = 0.001f;
    EmitMonster(monster, MonsterAction::WINDUP, feet);
}

void World::StepMawComings(const size_t index, const Float delta_seconds)
{
    HazardState &state = hazardStates[index];
    state.phaseTime += delta_seconds;
    const auto emit = [&](const MonsterAction action)
    {
        GameEvent event;
        event.type = EventType::MONSTER;
        event.a = static_cast<UInt8>(index);
        event.b = static_cast<UInt8>(action);
        event.c = static_cast<UInt8>(MonsterKind::MAW);
        event.p0 = state.position;
        EmitEvent(event);
    };
    if (state.away)
    {
        state.stayTimer -= delta_seconds;
        if (state.stayTimer > 0.0f)
        {
            return;
        }
        if (!MawSlotFree(index))
        {
            state.stayTimer = random.NextRange(3.0f, 6.0f);
            return;
        }
        // Come back somewhere else on the ground floor, away from everyone.
        for (int attempt = 0; attempt < 12; ++attempt)
        {
            FVec3 spot;
            if (RandomSpot(10.0f, true, spot) && MawCanStand(spot) &&
                MawCanStand(spot + ForwardXZ(state.yaw) * 1.5f))
            {
                state.position = spot;
                state.stuckAnchor = spot;
                state.path.clear();
                state.pathIndex = 0;
                state.hunting = -1;
                state.maw = MawState::IDLE;
                state.timer = 0.0f;
                state.away = false;
                state.health = MAW_HEALTH;
                state.rageTimer = 0.0f;
                state.rageTarget = -1;
                state.phase = MonsterPhase::ARRIVING;
                state.phaseTime = 0.0f;
                state.gate = random.NextUnit() < 0.7f;
                emit(state.gate ? MonsterAction::ARRIVE_GATE : MonsterAction::ARRIVE_POOF);
                return;
            }
            state.yaw = random.NextRange(-math::PI, math::PI);
        }
        state.stayTimer = 2.0f;
        return;
    }
    switch (state.phase)
    {
    case MonsterPhase::ARRIVING:
        if (state.phaseTime >= ArriveSeconds(state.gate))
        {
            state.phase = MonsterPhase::ACTIVE;
            state.phaseTime = 0.0f;
            state.stayTimer = random.NextRange(30.0f, 60.0f);
        }
        break;
    case MonsterPhase::LEAVING:
        if (state.phaseTime >= ArriveSeconds(state.gate))
        {
            state.away = true;
            state.stayTimer = random.NextRange(8.0f, 18.0f);
        }
        break;
    case MonsterPhase::ACTIVE:
        state.stayTimer -= delta_seconds;
        if (state.stayTimer <= 0.0f && state.maw == MawState::IDLE && state.rageTimer <= 0.0f)
        {
            state.phase = MonsterPhase::LEAVING;
            state.phaseTime = 0.0f;
            state.hunting = -1;
            state.gate = random.NextUnit() < 0.65f;
            emit(state.gate ? MonsterAction::LEAVE_GATE : MonsterAction::LEAVE_POOF);
        }
        break;
    }
}

void World::StepDrops(const Float delta_seconds)
{
    if (match.phase == MatchPhase::PLAYING)
    {
        dropTimer -= delta_seconds;
        if (dropTimer <= 0.0f)
        {
            // No good spot this time: try again shortly rather than skipping a whole drop.
            dropTimer = 1.0f;
            FVec3 spot;
            if (static_cast<int>(drops.size()) < MAX_DROPS && RandomSpot(3.0f, false, spot))
            {
                Bool crowded = false;
                for (const Drop &other : drops)
                {
                    crowded |= math::GetLength(other.landing - spot) < 5.0f;
                }
                for (const Pickup &pickup : pickups)
                {
                    crowded |= math::GetLength(pickup.position - spot) < 2.0f;
                }
                if (!crowded)
                {
                    dropTimer = random.NextRange(6.0f, 11.0f);
                    Drop drop;
                    drop.id = nextDropId++;
                    if (nextDropId == 0)
                    {
                        nextDropId = 1;
                    }
                    // A little over half are power-ups; the rest are the sky-only guns.
                    if (random.NextUnit() < 0.65f)
                    {
                        drop.kind = static_cast<PickupKind>(static_cast<int>(PickupKind::POWER_TITAN) +
                                                            random.NextInt(0, static_cast<int>(PowerKind::COUNT) - 2));
                    }
                    else
                    {
                        drop.kind = static_cast<PickupKind>(static_cast<int>(PickupKind::WEAPON_BEES) + random.NextInt(0, 4));
                    }
                    drop.landing = spot;
                    drop.sky = DropSky(spot);
                    drops.push_back(drop);
                    GameEvent event;
                    event.type = EventType::DROP;
                    event.b = static_cast<UInt8>(drop.kind);
                    event.c = static_cast<UInt8>(DropAction::FALLING);
                    event.p0 = spot;
                    EmitEvent(event);
                }
            }
        }
    }
    for (size_t index = 0; index < drops.size();)
    {
        Drop &drop = drops[index];
        drop.age += delta_seconds;
        const auto event_for = [&](const DropAction action)
        {
            GameEvent event;
            event.type = EventType::DROP;
            event.b = static_cast<UInt8>(drop.kind);
            event.c = static_cast<UInt8>(action);
            event.p0 = drop.landing;
            EmitEvent(event);
        };
        if (!drop.landed && DropHeight(drop) <= 0.0f)
        {
            drop.landed = true;
            event_for(DropAction::LANDED);
        }
        Bool taken = false;
        if (drop.landed)
        {
            const FVec3 center = drop.landing + FVec3{0.0f, 0.6f, 0.0f};
            for (int i = 0; i < MAX_PLAYERS && !taken; ++i)
            {
                Player &player = players[i];
                if (!player.active || !player.alive ||
                    LengthXZ(player.move.position - drop.landing) > (IsPowerPickup(drop.kind) ? 2.4f : 1.8f) ||
                    std::fabs(player.move.position.y + 0.9f - center.y) > 2.5f ||
                    !TryGivePickup(player, drop.kind))
                {
                    continue;
                }
                taken = true;
                GameEvent event;
                event.type = EventType::PICKUP;
                event.a = static_cast<UInt8>(i);
                event.b = static_cast<UInt8>(drop.kind);
                event.c = 255;
                event.p0 = drop.landing;
                EmitEvent(event);
            }
        }
        if (!taken && drop.age > drop.sky / DROP_FALL_SPEED + DROP_LIFETIME)
        {
            event_for(DropAction::EXPIRED);
            taken = true;
        }
        if (taken)
        {
            drops.erase(drops.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }
        ++index;
    }
}

void World::StepPower(const int player_id, const Float delta_seconds)
{
    Player &player = players[player_id];
    // Track the hardest fall since leaving the ground, for Meteor landings.
    if (!player.move.onGround)
    {
        player.fallPeak = std::max(player.fallPeak, -player.move.velocity.y);
    }
    else
    {
        if (player.power == PowerKind::METEOR && player.fallPeak > METEOR_MIN_FALL)
        {
            Projectile blast;
            blast.owner = static_cast<UInt8>(player_id);
            blast.kind = ProjectileKind::METEOR;
            blast.id = 0;
            player.fallPeak = 0.0f;
            Explode(blast, player.move.position + FVec3{0.0f, 0.3f, 0.0f});
            if (!player.alive)
            {
                return;
            }
        }
        if (player.power == PowerKind::TITAN && player.fallPeak > TITAN_QUAKE_FALL)
        {
            // Ground pound.
            for (int i = 0; i < MAX_PLAYERS; ++i)
            {
                Player &other = players[i];
                const FVec3 offset = other.move.position - player.move.position;
                if (i != player_id && other.active && other.alive && other.power != PowerKind::TITAN &&
                    LengthXZ(offset) < TITAN_QUAKE_RADIUS && std::fabs(offset.y) < 2.5f)
                {
                    ContactKill(i, player_id, DamageSource::STOMP, 0);
                }
            }
            GameEvent quake;
            quake.type = EventType::CONTACT;
            quake.a = static_cast<UInt8>(player_id);
            quake.b = 3;
            quake.c = NO_PLAYER;
            quake.p0 = player.move.position;
            EmitEvent(quake);
        }
        player.fallPeak = 0.0f;
    }
    if (player.power == PowerKind::NONE)
    {
        return;
    }
    const FVec3 me = player.move.position;

    if (player.power == PowerKind::LASER)
    {
        // Fires on its own along wherever you look: aiming is up to you.
        player.laserTimer -= delta_seconds;
        if (player.laserTimer > 0.0f || player.chickenTimer > 0.0f)
        {
            return;
        }
        player.laserTimer = LASER_INTERVAL;
        const FVec3 eye = PlayerEye(player);
        const FVec3 aim = math::GetDirectionFromYawPitch(player.yaw, player.pitch);
        const TraceResult trace = Trace(eye, aim, LASER_RANGE, player_id);
        GameEvent event;
        event.type = EventType::LASER;
        event.a = static_cast<UInt8>(player_id);
        event.b = trace.hitPlayer >= 0 ? static_cast<UInt8>(trace.hitPlayer) : NO_PLAYER;
        event.p0 = eye;
        event.p1 = trace.end;
        EmitEvent(event);
        if (trace.hitPlayer >= 0)
        {
            Kill(trace.hitPlayer, player_id, DamageSource::LASER, trace.headshot);
        }
        else if (trace.hitMonster >= 0)
        {
            DamageMonster(static_cast<size_t>(trace.hitMonster), player_id, trace.hitMonster >= MAW_TARGET ? 150 : 300);
        }
        return;
    }

    // Kills by touch.
    DamageSource source = DamageSource::STOMP;
    UInt8 style = 0;
    switch (player.power)
    {
    case PowerKind::TITAN:
        source = DamageSource::STOMP;
        style = 0;
        break;
    case PowerKind::RAMPAGE:
        source = DamageSource::RAMPAGE;
        style = 1;
        // Only while charging along.
        if (LengthXZ(player.move.velocity) < 2.5f)
        {
            return;
        }
        break;
    case PowerKind::GLUTTON:
        source = DamageSource::DEVOUR;
        style = 2;
        break;
    case PowerKind::MAW:
        source = DamageSource::MAW;
        style = 4;
        break;
    default:
        return;
    }
    // The Maw bites whatever is in front of its head, with a moment between snaps.
    const FVec3 bite = MawBiteCenter(me, player.yaw);
    if (player.power == PowerKind::MAW)
    {
        player.laserTimer -= delta_seconds;
        if (player.laserTimer > 0.0f)
        {
            return;
        }
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player &other = players[i];
        if (i == player_id || !other.active || !other.alive || other.power == player.power)
        {
            continue;
        }
        const FVec3 offset = other.move.position - me;
        Bool touched = false;
        if (player.power == PowerKind::TITAN)
        {
            touched = LengthXZ(offset) < 2.4f && offset.y > -0.8f && offset.y < 2.8f;
        }
        else if (player.power == PowerKind::RAMPAGE)
        {
            touched = LengthXZ(offset) < 2.1f && std::fabs(offset.y) < 2.0f;
        }
        else if (player.power == PowerKind::MAW)
        {
            const FVec3 to_bite = other.move.position - bite;
            touched = LengthXZ(to_bite) < MAW_BITE_RADIUS && to_bite.y > -0.8f && to_bite.y < 2.0f;
        }
        else
        {
            touched = math::GetLength(offset) < GLUTTON_BITE;
        }
        if (!touched)
        {
            continue;
        }
        if (player.power == PowerKind::RAMPAGE)
        {
            // Sent flying (the gibs follow this).
            const Float speed = std::max(LengthXZ(player.move.velocity), 1.0f);
            other.move.velocity = FVec3{player.move.velocity.x, 0.0f, player.move.velocity.z} * (16.0f / speed) +
                                  FVec3{0.0f, 10.0f, 0.0f};
        }
        ContactKill(i, player_id, source, style);
        if (player.power == PowerKind::MAW)
        {
            player.laserTimer = MAW_COOLDOWN * 0.5f;
        }
        if (player.power == PowerKind::GLUTTON)
        {
            // Every meal heals.
            player.health = static_cast<Int16>(std::min(200, player.health + 50));
        }
    }
    // Monsters don't survive it either.
    for (size_t m = 0; m < monsters.size(); ++m)
    {
        if (MonsterPresence(monsters[m]) < 0.5f)
        {
            continue;
        }
        const primitive::AxisAlignedBox bounds = MonsterBounds(monsters[m]);
        const FVec3 closest{math::Clamp(me.x, bounds.min.x, bounds.max.x), math::Clamp(me.y + 0.9f, bounds.min.y, bounds.max.y),
                            math::Clamp(me.z, bounds.min.z, bounds.max.z)};
        const Float reach = player.power == PowerKind::TITAN ? 2.0f : player.power == PowerKind::MAW ? 2.8f : 1.4f;
        if (math::GetLength(closest - (me + FVec3{0.0f, 0.9f, 0.0f})) < reach)
        {
            DamageMonster(m, player_id, 1000);
        }
    }
    // The Maw is too big to kill in one go, but it feels it.
    for (size_t h = 0; h < hazardStates.size() && h < arena.hazards.size(); ++h)
    {
        if (arena.hazards[h].kind != HazardKind::MAW || !MawShootable(hazardStates[h]))
        {
            continue;
        }
        if (MawDistance(hazardStates[h], me + FVec3{0.0f, 0.9f, 0.0f}) < 1.0f)
        {
            DamageMaw(h, player_id, static_cast<Int16>(600.0f * delta_seconds));
        }
    }
}
} // namespace evo
