#include "game/bot.h"

namespace evo
{
namespace
{
const Char *BOT_NAMES[] = {"Vex",   "Kora",  "Drift", "Nyx",    "Rook",  "Sable",
                           "Talon", "Quill", "Ember", "Juniper", "Onyx", "Wren"};

constexpr Float THINK_INTERVAL = 0.12f;
constexpr Float FORGET_SECONDS = 3.0f;

// How far a bot can spot enemies: 45 m for the weakest bots, 75 m for the strongest.
Float SightRange(const Float skill)
{
    return 45.0f + 30.0f * skill;
}

Float TurnToward(const Float current, const Float desired, const Float max_step)
{
    const Float delta = math::GetWrappedAngle(desired - current);
    return math::GetWrappedAngle(current + math::Clamp(delta, -max_step, max_step));
}

WeaponId ChooseWeapon(const Player &bot, const Bool has_target, const Float distance, const Player *target)
{
    if (bot.infected)
    {
        return bot.weapon;
    }
    const auto usable = [&bot](const WeaponId weapon)
    {
        const int index = static_cast<int>(weapon);
        return bot.hasWeapon[index] && bot.ammo[index] > 0;
    };
    if (has_target && target != nullptr)
    {
        const Bool frozen = target->freezeTimer > 0.0f;
        const Bool shrunk = target->shrinkTimer > 0.0f;
        // Close enough to jab: nothing beats sending them up as a firework.
        if (distance < RECTIFIER_RANGE - 0.4f && target->rocketTimer <= 0.0f && usable(WeaponId::RECTIFIER))
        {
            return WeaponId::RECTIFIER;
        }
        // A chicken dies to anything: use the fastest-firing thing in hand.
        if (target->chickenTimer > 0.0f)
        {
            const WeaponId quick[] = {WeaponId::RIFLE, WeaponId::PEEL, WeaponId::SCATTER, WeaponId::RAIL};
            for (const WeaponId weapon : quick)
            {
                if (usable(weapon))
                {
                    return weapon;
                }
            }
        }
        // Monster guns first: they're the best things a bot can be holding.
        if (distance > 6.0f && distance < 60.0f && usable(WeaponId::GAZE))
        {
            return WeaponId::GAZE;
        }
        if (distance > 5.0f && distance < 25.0f && usable(WeaponId::JELLY))
        {
            return WeaponId::JELLY;
        }
        if (distance > 4.0f && distance < 25.0f && usable(WeaponId::BUDDY) && target->move.onGround)
        {
            return WeaponId::BUDDY;
        }
        if (!frozen && target->power == PowerKind::NONE && target->chickenTimer <= 0.0f && distance > 5.0f &&
            distance < 35.0f && usable(WeaponId::POLYMORPH))
        {
            return WeaponId::POLYMORPH;
        }
        if (distance > 6.0f && distance < 28.0f && usable(WeaponId::ANVIL) && target->move.onGround)
        {
            return WeaponId::ANVIL;
        }
        if (distance > 4.0f && distance < 22.0f && usable(WeaponId::BOWLING) && target->move.onGround &&
            std::fabs(target->move.position.y - bot.move.position.y) < 1.0f)
        {
            return WeaponId::BOWLING;
        }
        if (distance > 4.0f && distance < 25.0f && usable(WeaponId::BEES))
        {
            return WeaponId::BEES;
        }
        // Frozen: hit them hard with anything that shatters.
        if (frozen)
        {
            const WeaponId hard[] = {WeaponId::RAIL, WeaponId::SCATTER, WeaponId::PEEL, WeaponId::NOVA,
                                     WeaponId::CLUCKER};
            for (const WeaponId weapon : hard)
            {
                if (usable(weapon) && (distance > 4.0f || (weapon != WeaponId::NOVA && weapon != WeaponId::CLUCKER)))
                {
                    return weapon;
                }
            }
        }
        if (!frozen && distance > 4.0f && distance < 30.0f && usable(WeaponId::FREEZE))
        {
            return WeaponId::FREEZE;
        }
        if (!frozen && !shrunk && distance > 4.0f && distance < 25.0f && usable(WeaponId::SHRINK))
        {
            return WeaponId::SHRINK;
        }
        if (distance > 8.0f && distance < 30.0f && usable(WeaponId::SINGULARITY))
        {
            return WeaponId::SINGULARITY;
        }
        if (!frozen && distance > 6.0f && distance < 30.0f && usable(WeaponId::GRAV) && target->floatTimer <= 0.0f)
        {
            return WeaponId::GRAV;
        }
        if (distance > 5.0f && distance < 30.0f && usable(WeaponId::CLUCKER))
        {
            return WeaponId::CLUCKER;
        }
        if (distance < 7.0f && usable(WeaponId::SCATTER))
        {
            return WeaponId::SCATTER;
        }
        if (distance > 22.0f && usable(WeaponId::RAIL))
        {
            return WeaponId::RAIL;
        }
        if (distance > 5.0f && distance < 30.0f && usable(WeaponId::DUBSTEP))
        {
            return WeaponId::DUBSTEP;
        }
        if (distance > 6.0f && distance < 28.0f && usable(WeaponId::CRICKET))
        {
            return WeaponId::CRICKET;
        }
        if (distance > 5.0f && distance < 30.0f && usable(WeaponId::NOVA))
        {
            return WeaponId::NOVA;
        }
        if (distance > 4.0f && distance < 22.0f && usable(WeaponId::PEEL))
        {
            return WeaponId::PEEL;
        }
        if (distance < 10.0f && usable(WeaponId::SCATTER))
        {
            return WeaponId::SCATTER;
        }
        if (usable(WeaponId::RIFLE) && !frozen)
        {
            return WeaponId::RIFLE;
        }
        if (distance > 10.0f && usable(WeaponId::SWAP))
        {
            return WeaponId::SWAP;
        }
        if (usable(WeaponId::RIFLE))
        {
            return WeaponId::RIFLE;
        }
        const WeaponId fallback[] = {WeaponId::RAIL, WeaponId::PEEL, WeaponId::SCATTER, WeaponId::CRICKET,
                                     WeaponId::FREEZE, WeaponId::SHRINK};
        for (const WeaponId weapon : fallback)
        {
            if (usable(weapon))
            {
                return weapon;
            }
        }
        if (distance > 4.0f && usable(WeaponId::NOVA))
        {
            return WeaponId::NOVA;
        }
        if (distance > 4.0f && usable(WeaponId::DUBSTEP))
        {
            return WeaponId::DUBSTEP;
        }
        return bot.weapon;
    }
    const WeaponId order[] = {WeaponId::NOVA,   WeaponId::SCATTER, WeaponId::RAIL,    WeaponId::PEEL,
                              WeaponId::DUBSTEP, WeaponId::FREEZE, WeaponId::CLUCKER, WeaponId::CRICKET};
    for (const WeaponId weapon : order)
    {
        if (usable(weapon))
        {
            return weapon;
        }
    }
    return WeaponId::RIFLE;
}

Float PickupDesire(const Player &bot, const PickupKind kind)
{
    // Zombies want brains, not guns.
    if (bot.infected)
    {
        return 0.0f;
    }
    const auto ammo_ratio = [&bot](const WeaponId weapon)
    {
        const int index = static_cast<int>(weapon);
        return static_cast<Float>(bot.ammo[index]) / static_cast<Float>(GetWeaponDef(weapon).maxAmmo);
    };
    const auto weapon_desire = [&](const WeaponId weapon)
    {
        return bot.hasWeapon[static_cast<int>(weapon)] ? (1.0f - ammo_ratio(weapon)) * 2.0f : 7.0f;
    };
    const auto ammo_desire = [&](const WeaponId weapon)
    {
        return bot.hasWeapon[static_cast<int>(weapon)] ? (1.0f - ammo_ratio(weapon)) * 2.5f : 0.3f;
    };
    switch (kind)
    {
    case PickupKind::HEALTH:
        return bot.health < MAX_HEALTH ? (MAX_HEALTH - bot.health) * 0.08f : 0.0f;
    case PickupKind::MEGA_HEALTH:
        return bot.health < MAX_MEGA_HEALTH ? 6.0f : 0.0f;
    case PickupKind::ARMOR:
        return bot.armor < MAX_ARMOR ? 4.0f : 0.0f;
    case PickupKind::WEAPON_NOVA:
        return weapon_desire(WeaponId::NOVA);
    case PickupKind::WEAPON_RAIL:
        return weapon_desire(WeaponId::RAIL);
    case PickupKind::WEAPON_SCATTER:
        return weapon_desire(WeaponId::SCATTER) * 0.9f;
    case PickupKind::WEAPON_DUBSTEP:
        return weapon_desire(WeaponId::DUBSTEP) * 0.8f;
    case PickupKind::WEAPON_PEEL:
        return weapon_desire(WeaponId::PEEL) * 0.85f;
    case PickupKind::AMMO_RIFLE:
        return (1.0f - ammo_ratio(WeaponId::RIFLE)) * 2.0f;
    case PickupKind::AMMO_NOVA:
        return ammo_desire(WeaponId::NOVA);
    case PickupKind::AMMO_RAIL:
        return ammo_desire(WeaponId::RAIL);
    case PickupKind::AMMO_SCATTER:
        return ammo_desire(WeaponId::SCATTER);
    case PickupKind::AMMO_DUBSTEP:
        return ammo_desire(WeaponId::DUBSTEP);
    case PickupKind::AMMO_PEEL:
        return ammo_desire(WeaponId::PEEL);
    case PickupKind::WEAPON_CRICKET:
        return weapon_desire(WeaponId::CRICKET) * 1.6f;
    case PickupKind::AMMO_CRICKET:
        return ammo_desire(WeaponId::CRICKET);
    case PickupKind::WEAPON_GRAV:
        return weapon_desire(WeaponId::GRAV) * 0.8f;
    case PickupKind::WEAPON_SHRINK:
        return weapon_desire(WeaponId::SHRINK) * 0.8f;
    case PickupKind::WEAPON_SWAP:
        return weapon_desire(WeaponId::SWAP) * 0.6f;
    case PickupKind::WEAPON_SINGULARITY:
        return weapon_desire(WeaponId::SINGULARITY) * 1.2f;
    case PickupKind::WEAPON_FREEZE:
        return weapon_desire(WeaponId::FREEZE) * 0.9f;
    case PickupKind::WEAPON_CLUCKER:
        return weapon_desire(WeaponId::CLUCKER) * 0.9f;
    case PickupKind::WEAPON_BEES:
        return weapon_desire(WeaponId::BEES) * 1.1f;
    case PickupKind::WEAPON_ANVIL:
        return weapon_desire(WeaponId::ANVIL) * 1.1f;
    case PickupKind::WEAPON_POLYMORPH:
        return weapon_desire(WeaponId::POLYMORPH) * 1.3f;
    case PickupKind::WEAPON_BOWLING:
        return weapon_desire(WeaponId::BOWLING) * 1.1f;
    case PickupKind::WEAPON_RECTIFIER:
        return weapon_desire(WeaponId::RECTIFIER) * 1.2f;
    case PickupKind::WEAPON_GAZE:
        return weapon_desire(WeaponId::GAZE) * 1.6f;
    case PickupKind::WEAPON_BUDDY:
        return weapon_desire(WeaponId::BUDDY) * 1.4f;
    case PickupKind::WEAPON_JELLY:
        return weapon_desire(WeaponId::JELLY) * 1.5f;
    case PickupKind::POWER_TITAN:
    case PickupKind::POWER_RAMPAGE:
    case PickupKind::POWER_OVERKILL:
    case PickupKind::POWER_LASER:
    case PickupKind::POWER_GLUTTON:
    case PickupKind::POWER_METEOR:
    case PickupKind::POWER_MAW:
        return bot.power == PowerKind::NONE && bot.chickenTimer <= 0.0f ? 4.0f : 0.0f;
    case PickupKind::GRENADES:
        return bot.grenades < MAX_GRENADES ? 1.0f + 0.5f * static_cast<Float>(MAX_GRENADES - bot.grenades) : 0.0f;
    case PickupKind::MINES:
        return bot.mines < MAX_MINES ? 1.5f : 0.0f;
    default:
        return 0.0f;
    }
}

// Picks the throw direction that lands a grenade about `distance` away horizontally and
// `rise` higher (both measured from the thrower's eye).
FVec3 GrenadeThrowDirection(const FVec3 &horizontal, const Float distance, const Float rise)
{
    constexpr Float SPEED = 19.0f;
    constexpr Float LIFT = 4.5f;
    constexpr Float HALF_GRAVITY = 9.0f;
    Float best_pitch = 0.3f;
    Float best_error = 1e9f;
    for (Float pitch = -0.4f; pitch <= 0.9f; pitch += 0.025f)
    {
        const Float vx = SPEED * std::cos(pitch);
        const Float vy = SPEED * std::sin(pitch) + LIFT;
        const Float discriminant = vy * vy - 4.0f * HALF_GRAVITY * rise;
        if (discriminant < 0.0f)
        {
            continue;
        }
        const Float time = (vy + std::sqrt(discriminant)) / (2.0f * HALF_GRAVITY);
        const Float error = std::fabs(vx * time - distance);
        if (error < best_error)
        {
            best_error = error;
            best_pitch = pitch;
        }
    }
    return math::GetNormalized(horizontal * std::cos(best_pitch) + FVec3{0.0f, std::sin(best_pitch), 0.0f});
}

void ChooseGoal(World &world, Player &bot)
{
    BotBrain &brain = bot.brain;
    const Arena &arena = world.arena;
    FVec3 goal =
        arena.waypoints[world.random.NextInt(0, static_cast<int>(arena.waypoints.size()) - 1)]
            .position;
    Float best = 0.6f;

    if (bot.infected)
    {
        // A zombie smells survivors nearby, from further and further as the round runs out, and
        // heads straight for the nearest one.
        const Float elapsed = 1.0f - world.match.timeRemaining / INFECTED_ROUND_SECONDS;
        Float nearest = 35.0f + 220.0f * elapsed * elapsed;
        for (const Player &other : world.players)
        {
            const Float distance = math::GetLength(other.move.position - bot.move.position);
            if (other.active && other.alive && !other.infected && distance < nearest)
            {
                nearest = distance;
                goal = other.move.position;
                best = 100.0f;
            }
        }
    }
    else if (brain.target >= 0 && world.time - brain.targetLastSeen < 5.0f)
    {
        goal = brain.targetLastPosition;
        // Powered up (stomp, ram, eat): go right at them.
        const Bool contact = bot.power == PowerKind::TITAN || bot.power == PowerKind::RAMPAGE || bot.power == PowerKind::MAW ||
                             bot.power == PowerKind::GLUTTON;
        best = contact ? 50.0f : 2.5f;
    }
    // A chicken just runs.
    if (bot.chickenTimer > 0.0f)
    {
        goal = arena.waypoints[world.random.NextInt(0, static_cast<int>(arena.waypoints.size()) - 1)].position;
        best = 50.0f;
    }

    for (const Drop &drop : world.drops)
    {
        const Float distance = math::GetLength(drop.landing - bot.move.position);
        const Float score = PickupDesire(bot, drop.kind) * 20.0f / (distance + 12.0f) + world.random.NextRange(0.0f, 0.4f);
        if (score > best)
        {
            best = score;
            goal = drop.landing;
        }
    }

    for (const Pickup &pickup : world.pickups)
    {
        if (!pickup.available && pickup.respawnTimer > 4.0f)
        {
            continue;
        }
        const Float distance = math::GetLength(pickup.position - bot.move.position);
        const Float score = PickupDesire(bot, pickup.kind) * 20.0f / (distance + 12.0f) +
                            world.random.NextRange(0.0f, 0.4f);
        if (score > best)
        {
            best = score;
            goal = pickup.position;
        }
    }

    const Float max_rise = bot.move.onGround ? 1.8f : 1e9f;
    int start = arena.FindNearestWaypoint(bot.move.position, true, max_rise);
    if (start < 0)
    {
        start = arena.FindNearestWaypoint(bot.move.position, false, max_rise);
    }
    if (start < 0)
    {
        start = arena.FindNearestWaypoint(bot.move.position, false);
    }
    const int end = arena.FindNearestWaypoint(goal, false);
    brain.path = arena.FindPath(start, end);
    brain.pathIndex = 0;
    brain.goalPosition = goal;
    brain.hasGoal = true;
    // Give long trips (up a tower, across the level) time to finish before rethinking.
    Float route_length = 0.0f;
    for (size_t i = 1; i < brain.path.size(); ++i)
    {
        route_length += math::GetLength(arena.waypoints[brain.path[i]].position - arena.waypoints[brain.path[i - 1]].position);
    }
    brain.repathTimer = std::max(world.random.NextRange(6.0f, 10.0f), route_length / 7.0f + 2.0f);
    if (bot.infected)
    {
        // The prey moves: keep re-planning.
        brain.repathTimer = world.random.NextRange(1.5f, 2.5f);
    }
}

void Perceive(World &world, const int player_id, Player &bot)
{
    BotBrain &brain = bot.brain;
    const FVec3 eye = World::PlayerEye(bot);
    const FVec3 view = math::GetDirectionFromYawPitch(bot.yaw, bot.pitch);
    int best = -1;
    Float best_score = 1e9f;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &other = world.players[i];
        // Someone dancing to the Dubstep Gun (or rectified) is already done for.
        if (i == player_id || !other.active || !other.alive || other.danceTimer > 0.0f || other.rocketTimer > 0.0f ||
            world.SameTeam(player_id, i))
        {
            continue;
        }
        const FVec3 chest = other.move.position + FVec3{0.0f, 1.1f, 0.0f};
        const FVec3 delta = chest - eye;
        const Float distance = math::GetLength(delta);
        if (distance > SightRange(bot.brain.skill))
        {
            continue;
        }
        const Bool attacked_by =
            bot.lastDamageFrom == i && world.time - bot.lastDamageTime < 2.0f;
        const Bool in_view =
            math::GetDotProduct(view, delta * (1.0f / std::max(distance, 0.01f))) > 0.3f;
        // In Infected everyone's on edge: zombies close by get noticed whichever way you face.
        const Float wary = world.InfectedMode() ? 20.0f : 6.0f;
        if (!in_view && !attacked_by && distance > wary && !bot.infected)
        {
            continue;
        }
        if (!world.arena.HasLineOfSight(eye, chest))
        {
            continue;
        }
        const Float score = distance - (i == brain.target ? 12.0f : 0.0f) - (attacked_by ? 15.0f : 0.0f);
        if (score < best_score)
        {
            best_score = score;
            best = i;
        }
    }
    if (best < 0)
    {
        return;
    }
    if (best != brain.target || world.time - brain.targetLastSeen > 1.0f)
    {
        // Weak bots take close to a second to react to a new enemy; strong ones about a third.
        brain.reactionTimer = 0.95f - 0.6f * brain.skill + world.random.NextRange(0.0f, 0.35f);
    }
    brain.target = best;
    brain.targetLastSeen = world.time;
    brain.targetLastPosition = world.players[best].move.position;
}
} // namespace

const Char *BotName(const int index)
{
    return BOT_NAMES[index % (sizeof(BOT_NAMES) / sizeof(BOT_NAMES[0]))];
}

void UpdateBot(
    World &world, const int player_id, const Float delta_seconds, MoveInput &input,
    FireRequest &fire
)
{
    Player &bot = world.players[player_id];
    BotBrain &brain = bot.brain;
    const Arena &arena = world.arena;
    const FVec3 eye = World::PlayerEye(bot);

    brain.thinkTimer -= delta_seconds;
    brain.reactionTimer -= delta_seconds;
    brain.repathTimer -= delta_seconds;
    brain.strafeTimer -= delta_seconds;
    brain.dodgeTimer -= delta_seconds;

    if (brain.target >= 0)
    {
        const Player &target = world.players[brain.target];
        if (!target.active || !target.alive || world.time - brain.targetLastSeen > FORGET_SECONDS)
        {
            brain.target = -1;
        }
    }
    if (brain.thinkTimer <= 0.0f)
    {
        brain.thinkTimer = THINK_INTERVAL;
        Perceive(world, player_id, bot);
    }

    const Bool target_visible = brain.target >= 0 && world.time - brain.targetLastSeen < 0.35f;
    const Player *target = brain.target >= 0 ? &world.players[brain.target] : nullptr;
    const Float target_distance =
        target != nullptr ? math::GetLength(target->move.position - bot.move.position) : 0.0f;

    // Gloat after a kill, unless someone shows up.
    if (brain.tauntTimer > 0.0f)
    {
        brain.tauntTimer -= delta_seconds;
        if (brain.tauntTimer <= 0.0f && !target_visible && bot.move.onGround)
        {
            world.HostEmote(player_id, static_cast<Emote>(1 + world.random.Next() % (EMOTE_COUNT - 1)));
        }
    }
    if (bot.emote != Emote::NONE)
    {
        if (!target_visible)
        {
            input.yaw = bot.yaw;
            return;
        }
        world.HostEmote(player_id, Emote::NONE);
    }

    bot.weapon = ChooseWeapon(bot, target_visible, target_distance, target);

    if (!brain.hasGoal || brain.repathTimer <= 0.0f)
    {
        ChooseGoal(world, bot);
    }

    // Just thrown by a pad: the pad's waypoint counts as reached, and the bot rides the arc
    // without steering so it lands where the pad aims.
    if (bot.move.padCooldown > 0.45f && !bot.move.onGround && !brain.padFlight)
    {
        brain.padFlight = true;
        while (brain.pathIndex < static_cast<int>(brain.path.size()) &&
               LengthXZ(arena.waypoints[brain.path[brain.pathIndex]].position - bot.move.position) < 3.0f)
        {
            ++brain.pathIndex;
        }
    }
    if (bot.move.onGround)
    {
        brain.padFlight = false;
    }

    FVec3 move_target = brain.goalPosition;
    while (brain.pathIndex < static_cast<int>(brain.path.size()))
    {
        const FVec3 node = arena.waypoints[brain.path[brain.pathIndex]].position;
        // Knocked off a ledge and now standing right under the next waypoint: plan again from here.
        if (bot.move.onGround && LengthXZ(node - bot.move.position) < 2.0f && node.y - bot.move.position.y > 1.8f)
        {
            brain.path.clear();
            brain.pathIndex = 0;
            brain.hasGoal = false;
            break;
        }
        const Bool reached = LengthXZ(node - bot.move.position) < 1.1f &&
                             std::fabs(node.y - bot.move.position.y) < 1.8f;
        if (!reached)
        {
            move_target = node;
            break;
        }
        ++brain.pathIndex;
    }
    if (brain.pathIndex >= static_cast<int>(brain.path.size()) &&
        LengthXZ(brain.goalPosition - bot.move.position) < 1.0f)
    {
        brain.hasGoal = false;
    }

    FVec3 to_move_target = move_target - bot.move.position;
    to_move_target.y = 0.0f;
    FVec3 move_direction = math::GetNormalized(to_move_target);
    brain.escapeTimer -= delta_seconds;
    if (brain.escapeTimer > 0.0f)
    {
        move_direction = brain.escapeDirection;
    }

    if (target_visible && target != nullptr)
    {
        FVec3 to_enemy = target->move.position - bot.move.position;
        to_enemy.y = 0.0f;
        const FVec3 enemy_direction = math::GetNormalized(to_enemy);
        const FVec3 perpendicular{enemy_direction.z, 0.0f, -enemy_direction.x};
        if (brain.strafeTimer <= 0.0f)
        {
            brain.strafeDirection = world.random.NextUnit() < 0.5f ? -1.0f : 1.0f;
            brain.strafeTimer = world.random.NextRange(0.5f, 1.4f);
        }
        Float preferred = 10.0f;
        if (bot.weapon == WeaponId::RAIL)
        {
            preferred = 25.0f;
        }
        else if (bot.weapon == WeaponId::NOVA || bot.weapon == WeaponId::DUBSTEP || bot.weapon == WeaponId::CRICKET)
        {
            preferred = 14.0f;
        }
        else if (bot.weapon == WeaponId::SCATTER)
        {
            preferred = 4.0f;
        }
        else if (bot.weapon == WeaponId::PEEL)
        {
            preferred = 12.0f;
        }
        // A survivor keeps its distance from a zombie and shoots it on the way.
        if (target != nullptr && target->infected && !bot.infected)
        {
            preferred = 20.0f;
        }
        // Shrunk or frozen prey up close: run in to squash or stab them.
        if (target != nullptr && (target->shrinkTimer > 0.0f || target->freezeTimer > 0.0f) &&
            LengthXZ(to_enemy) < 14.0f)
        {
            preferred = 0.0f;
        }
        const Float horizontal_distance = LengthXZ(to_enemy);
        Float approach = 0.0f;
        if (horizontal_distance > preferred + 4.0f)
        {
            approach = 1.0f;
        }
        else if (horizontal_distance < preferred - 4.0f)
        {
            approach = -1.0f;
        }
        const FVec3 combat = math::GetNormalized(
            perpendicular * brain.strafeDirection + enemy_direction * (approach * 0.8f)
        );
        move_direction = math::GetNormalized(combat * 0.7f + move_direction * 0.3f);

        if (brain.dodgeTimer <= 0.0f && bot.move.onGround)
        {
            brain.dodgeTimer = world.random.NextRange(2.0f, 5.0f) * (1.6f - brain.skill);
            input.dodge = brain.strafeDirection > 0.0f ? DodgeDirection::RIGHT : DodgeDirection::LEFT;
        }
    }

    // A zombie that can see its prey just runs at it.
    if (bot.infected && target_visible && target != nullptr)
    {
        FVec3 chase = target->move.position - bot.move.position;
        chase.y = 0.0f;
        if (LengthXZ(chase) > 0.1f)
        {
            move_direction = math::GetNormalized(chase);
        }
    }

    // Keep clear of lava, spike plates and the Maw's reach; climb out of lava right away.
    for (const Hazard &hazard : arena.hazards)
    {
        FVec3 center = hazard.position;
        Float half_x = (hazard.area.max.x - hazard.area.min.x) * 0.5f;
        Float half_z = (hazard.area.max.z - hazard.area.min.z) * 0.5f;
        if (hazard.kind == HazardKind::MAW)
        {
            const size_t index = static_cast<size_t>(&hazard - arena.hazards.data());
            if (index >= world.hazardStates.size())
            {
                continue;
            }
            const HazardState &maw = world.hazardStates[index];
            if (maw.away)
            {
                continue;
            }
            center = MawBiteCenter(maw.position, maw.yaw);
            // Give a hunting serpent a wide berth.
            half_x = half_z = (MAW_BITE_RADIUS + (maw.hunting == player_id ? 1.5f : 0.3f)) * 0.75f;
        }
        const Float margin = hazard.kind == HazardKind::MAW ? 1.0f : 2.0f;
        const FVec3 offset = bot.move.position - center;
        if (std::fabs(offset.y) > 2.5f)
        {
            continue;
        }
        const Float out_x = std::fabs(offset.x) - half_x;
        const Float out_z = std::fabs(offset.z) - half_z;
        const Float gap = std::max(out_x, out_z);
        if (gap > margin)
        {
            continue;
        }
        FVec3 away{offset.x, 0.0f, offset.z};
        if (LengthXZ(away) < 0.01f)
        {
            away = FVec3{1.0f, 0.0f, 0.0f};
        }
        away = math::GetNormalized(away);
        const Float push = gap < 0.0f ? 3.0f : (margin - gap) / margin * 1.5f;
        FVec3 steered = move_direction + away * push;
        // Heading straight at it: the push cancels the route, so swing around it instead.
        if (LengthXZ(steered) < 0.6f || math::GetDotProduct(move_direction, away) < -0.8f)
        {
            const FVec3 side{-away.z, 0.0f, away.x};
            steered = side * (math::GetDotProduct(side, move_direction) >= 0.0f ? 1.0f : -1.0f) + away * 0.5f;
        }
        move_direction = math::GetNormalized(steered);
        if (gap < 0.0f && hazard.kind == HazardKind::LAVA && bot.move.onGround)
        {
            input.jump = true;
        }
    }

    // Better bots notice armed enemy mines nearby and steer around them.
    if (world.random.NextUnit() < 0.2f + 0.8f * brain.skill)
    {
        for (const Projectile &mine : world.projectiles)
        {
            if (mine.kind != ProjectileKind::MINE || !mine.armed || mine.owner == player_id)
            {
                continue;
            }
            FVec3 away = bot.move.position - mine.position;
            away.y = 0.0f;
            const Float distance = LengthXZ(away);
            if (distance > 4.5f || distance < 0.01f || std::fabs(mine.position.y - bot.move.position.y) > 2.0f)
            {
                continue;
            }
            const Float push = (4.5f - distance) / 4.5f * (0.5f + brain.skill);
            move_direction = math::GetNormalized(move_direction + away * (push / distance));
        }
    }

    Float desired_yaw = bot.yaw;
    Float desired_pitch = 0.0f;
    FVec3 aim_point;
    if (target_visible && target != nullptr)
    {
        aim_point = target->move.position + FVec3{0.0f, 1.15f, 0.0f};
        if (bot.infected)
        {
            // Lob the vomit so it comes down on them.
            const Float travel = target_distance / VOMIT_SPEED;
            FVec3 lead = target->move.velocity * (travel * brain.skill);
            lead.y = 0.0f;
            aim_point = target->move.position + lead;
            aim_point.y += std::max(0.0f, 0.5f * 18.0f * travel * travel - 3.0f * travel);
        }
        else if (bot.weapon == WeaponId::NOVA || bot.weapon == WeaponId::GRAV || bot.weapon == WeaponId::SINGULARITY ||
            bot.weapon == WeaponId::CLUCKER)
        {
            const Float travel = target_distance / GetWeaponDef(bot.weapon).projectileSpeed;
            FVec3 lead = target->move.velocity * (travel * brain.skill);
            lead.y = 0.0f;
            aim_point = target->move.position + lead;
            aim_point.y += target->move.onGround ? 0.3f : 1.0f;
        }
        else if (bot.weapon == WeaponId::CRICKET)
        {
            // Aim at the feet so a near miss still bursts beside them.
            const Float travel = target_distance / GetWeaponDef(WeaponId::CRICKET).projectileSpeed;
            FVec3 lead = target->move.velocity * (travel * brain.skill);
            lead.y = 0.0f;
            aim_point = target->move.position + lead;
            aim_point.y += target->move.onGround ? 0.4f : 1.0f;
        }
        else if (bot.weapon == WeaponId::PEEL)
        {
            // Lobbed: lead the target, and aim high enough for the arc to come down on them.
            const Float travel = target_distance / GetWeaponDef(WeaponId::PEEL).projectileSpeed;
            FVec3 lead = target->move.velocity * (travel * brain.skill);
            lead.y = 0.0f;
            aim_point = aim_point + lead;
            aim_point.y += std::max(0.0f, 0.5f * 18.0f * travel * travel - 5.0f * travel) - 0.6f;
        }
        else if (bot.weapon == WeaponId::RAIL && brain.skill > 0.6f)
        {
            aim_point.y = target->move.position.y + 1.45f;
        }
        // Aim wanders around the target; weaker bots wander further and faster, and a
        // moving target throws their aim off more.
        const Float target_speed = LengthXZ(target->move.velocity);
        const Float error_limit =
            (0.2f * (1.0f - brain.skill) + 0.03f) * (1.0f + target_speed * 0.04f);
        const Float wobble = 2.2f - 1.2f * brain.skill;
        brain.aimErrorYaw = math::Clamp(
            brain.aimErrorYaw + world.random.NextRange(-1.0f, 1.0f) * delta_seconds * wobble,
            -error_limit, error_limit
        );
        brain.aimErrorPitch = math::Clamp(
            brain.aimErrorPitch + world.random.NextRange(-1.0f, 1.0f) * delta_seconds * wobble * 0.6f,
            -error_limit * 0.6f, error_limit * 0.6f
        );
        math::GetYawPitchFromDirection(aim_point - eye, desired_yaw, desired_pitch);
        // Holding a beam on someone is steadier work than snapping shots.
        const Float steadiness = bot.weapon == WeaponId::DUBSTEP ? 0.35f : 1.0f;
        desired_yaw += brain.aimErrorYaw * steadiness;
        desired_pitch += brain.aimErrorPitch * steadiness;
    }
    else if (LengthXZ(move_direction) > 0.1f)
    {
        desired_yaw = std::atan2(move_direction.x, move_direction.z);
    }

    const Float turn = (1.8f + 5.0f * brain.skill) * delta_seconds;
    bot.yaw = TurnToward(bot.yaw, desired_yaw, turn);
    bot.pitch = math::Clamp(TurnToward(bot.pitch, desired_pitch, turn), -1.45f, 1.45f);

    input.yaw = bot.yaw;
    input.forward = brain.padFlight ? 0.0f : math::GetDotProduct(move_direction, ForwardXZ(bot.yaw));
    input.right = brain.padFlight ? 0.0f : math::GetDotProduct(move_direction, RightXZ(bot.yaw));
    // The Maw bursts at prey it can see, saving some stamina rather than running itself dry.
    input.sprint = bot.power == PowerKind::MAW && target_visible && target != nullptr && target_distance < 22.0f &&
                   (bot.stamina > 0.15f || target_distance < 8.0f);

    brain.throwTimer -= delta_seconds;
    brain.mineTimer -= delta_seconds;
    if (target_visible && target != nullptr && brain.reactionTimer <= 0.0f && brain.throwTimer <= 0.0f &&
        bot.grenades > 0 && target_distance > 7.0f && target_distance < 26.0f &&
        bot.throwCooldown <= 0.0f)
    {
        brain.throwTimer = world.random.NextRange(4.0f, 9.0f) * (1.4f - 0.6f * brain.skill);
        FVec3 lead = target->move.velocity * (0.8f * brain.skill);
        lead.y = 0.0f;
        const FVec3 landing = target->move.position + lead;
        FVec3 horizontal = landing - eye;
        horizontal.y = 0.0f;
        const Float distance = LengthXZ(horizontal);
        if (distance > 1.0f)
        {
            const Float miss = (1.0f - brain.skill) * 0.12f;
            horizontal = math::GetNormalized(horizontal + RightXZ(bot.yaw) * world.random.NextRange(-miss, miss) * distance);
            fire.throwGrenade = true;
            fire.origin = eye;
            fire.throwDirection = GrenadeThrowDirection(horizontal, distance, landing.y + 0.3f - eye.y);
        }
    }
    else if (!target_visible && brain.mineTimer <= 0.0f && bot.mines > 0 && bot.move.onGround &&
             bot.throwCooldown <= 0.0f)
    {
        brain.mineTimer = world.random.NextRange(20.0f, 40.0f);
        fire.placeMine = true;
        fire.origin = eye;
        fire.throwDirection = math::GetNormalized(ForwardXZ(bot.yaw) * 0.35f + FVec3{0.0f, -1.0f, 0.0f});
    }

    const Bool wants_move = LengthXZ(move_direction) > 0.1f;
    if (wants_move && bot.move.onGround && LengthXZ(bot.move.velocity) < 1.5f)
    {
        brain.stuckTimer += delta_seconds;
    }
    else
    {
        brain.stuckTimer = std::max(0.0f, brain.stuckTimer - delta_seconds);
    }
    if (brain.stuckTimer > 0.5f && bot.move.onGround)
    {
        input.jump = true;
    }
    if (brain.stuckTimer > 2.0f)
    {
        brain.hasGoal = false;
        brain.path.clear();
        brain.stuckTimer = 0.0f;
        // Wedged in a corner the routes can't get out of: pick the most open direction and run.
        Float best_room = -1.0f;
        for (int k = 0; k < 8; ++k)
        {
            const Float yaw = static_cast<Float>(k) * math::PI * 0.25f + world.random.NextRange(-0.3f, 0.3f);
            const FVec3 direction{std::sin(yaw), 0.0f, std::cos(yaw)};
            RayHit hit;
            const Float room = arena.RayCast(bot.move.position + FVec3{0.0f, 0.5f, 0.0f}, direction, 8.0f, hit)
                                   ? hit.distance
                                   : 8.0f;
            if (room > best_room)
            {
                best_room = room;
                brain.escapeDirection = direction;
            }
        }
        brain.escapeTimer = 1.2f;
    }
    if (target_visible && bot.move.onGround && world.random.NextUnit() < 0.004f)
    {
        input.jump = true;
    }

    brain.burstTimer -= delta_seconds;
    brain.burstPause -= delta_seconds;
    if (target_visible && target != nullptr && brain.reactionTimer <= 0.0f && brain.burstPause <= 0.0f)
    {
        // Close enough to stab: bots go for the blade now and then.
        if (target_distance < MELEE_RANGE + 0.3f && world.CanMelee(bot) &&
            world.random.NextUnit() < delta_seconds * (1.0f + 3.0f * brain.skill))
        {
            fire.melee = true;
            fire.origin = eye;
            fire.throwDirection = math::GetNormalized(target->move.position + FVec3{0.0f, 0.9f, 0.0f} - eye);
            return;
        }
        // Zombies vomit at range; up close they just grab.
        if (bot.infected && (target_distance < 4.0f || target_distance > 22.0f))
        {
            return;
        }
        const Bool splashes = !bot.infected && (bot.weapon == WeaponId::NOVA || bot.weapon == WeaponId::CRICKET ||
                              bot.weapon == WeaponId::GRAV || bot.weapon == WeaponId::SINGULARITY ||
                              bot.weapon == WeaponId::CLUCKER);
        if (splashes && target_distance < (bot.weapon == WeaponId::SINGULARITY ? 7.0f : 3.5f))
        {
            return;
        }
        const FVec3 view = math::GetDirectionFromYawPitch(bot.yaw, bot.pitch);
        const FVec3 exact = math::GetNormalized(aim_point - eye);
        Float tolerance = 0.12f;
        if (bot.infected)
        {
            tolerance = 0.2f;
        }
        else if (bot.weapon == WeaponId::CLUCKER)
        {
            tolerance = 0.25f;
        }
        else if (splashes)
        {
            tolerance = 0.09f;
        }
        else if (bot.weapon == WeaponId::DUBSTEP)
        {
            tolerance = 0.15f;
        }
        else if (bot.weapon == WeaponId::PEEL)
        {
            tolerance = 0.07f;
        }
        else if (bot.weapon == WeaponId::RAIL)
        {
            tolerance = 0.04f;
        }
        if (std::acos(math::Clamp(math::GetDotProduct(view, exact), -1.0f, 1.0f)) < tolerance)
        {
            fire.fire = true;
            fire.origin = eye;
            fire.direction = view;
            // Shoot in bursts and stop to re-aim in between, longer pauses for weaker bots. The
            // Dubstep beam has to stay on, so it's held.
            if (bot.weapon == WeaponId::DUBSTEP)
            {
                brain.burstTimer = -1.0f;
            }
            else if (brain.burstTimer <= -0.5f)
            {
                brain.burstTimer = 0.35f + 0.6f * brain.skill;
            }
            else if (brain.burstTimer <= 0.0f)
            {
                brain.burstPause = world.random.NextRange(0.4f, 0.9f) * (1.3f - brain.skill);
                brain.burstTimer = -1.0f;
            }
        }
    }
}
} // namespace evo
