// Drawing and sounds for the chaos: monsters and their gates, sky crates, power-ups and chickens.
#include "game/game_scene.h"
#include "game/player_pose.h"

namespace evo
{
namespace
{
const FVec3 GATE_COLOR{0.6f, 0.25f, 1.0f};

FVec3 MonsterColor(const MonsterKind kind)
{
    switch (kind)
    {
    case MonsterKind::GAZER:
        return DamageSourceColor(DamageSource::GAZER);
    case MonsterKind::BOOMER:
        return DamageSourceColor(DamageSource::BOOMER);
    case MonsterKind::THUMPER:
        return DamageSourceColor(DamageSource::THUMPER);
    default:
        return DamageSourceColor(DamageSource::MAW);
    }
}

const Char *MonsterName(const MonsterKind kind)
{
    switch (kind)
    {
    case MonsterKind::GAZER:
        return "A GAZER";
    case MonsterKind::BOOMER:
        return "BOOMERS";
    case MonsterKind::THUMPER:
        return "A THUMPER";
    default:
        return "THE MAW";
    }
}
} // namespace

void GameScene::HandleChaosEvent(const GameEvent &event)
{
    const Bool demo = screen != Screen::IN_MATCH;
    const int local = session.localPlayer;
    switch (event.type)
    {
    case EventType::MONSTER:
    {
        const auto action = static_cast<MonsterAction>(event.b);
        const auto kind = static_cast<MonsterKind>(event.c % static_cast<int>(MonsterKind::COUNT));
        const FVec3 color = MonsterColor(kind);
        // Clients learn about a Maw arriving or leaving here, before the next snapshot.
        if (kind == MonsterKind::MAW && session.mode == net::SessionMode::CLIENT && event.a < world.hazardStates.size())
        {
            HazardState &state = world.hazardStates[event.a];
            if (action == MonsterAction::ARRIVE_GATE || action == MonsterAction::ARRIVE_POOF)
            {
                state.away = false;
                state.phase = MonsterPhase::ARRIVING;
                state.phaseTime = 0.0f;
                state.position = event.p0;
                state.gate = action == MonsterAction::ARRIVE_GATE;
            }
            else if (action == MonsterAction::DIE)
            {
                state.away = true;
                state.health = 0;
            }
            else if (action == MonsterAction::LEAVE_GATE || action == MonsterAction::LEAVE_POOF)
            {
                state.phase = MonsterPhase::LEAVING;
                state.phaseTime = 0.0f;
                state.gate = action == MonsterAction::LEAVE_GATE;
            }
        }
        // Where a gate opens: on the floor under the monster.
        FVec3 floor = event.p0;
        RayHit hit;
        if (world.arena.RayCast(event.p0 + FVec3{0.0f, 0.3f, 0.0f}, {0.0f, -1.0f, 0.0f}, 12.0f, hit))
        {
            floor = event.p0 + FVec3{0.0f, 0.3f - hit.distance, 0.0f};
        }
        switch (action)
        {
        case MonsterAction::ARRIVE_GATE:
        case MonsterAction::LEAVE_GATE:
            effects.AddSpawnColumn(floor, GATE_COLOR);
            for (int k = 0; k < 8; ++k)
            {
                const Float angle = static_cast<Float>(k) * 0.785f;
                effects.AddSparks(floor + FVec3{std::sin(angle) * 1.6f, 0.1f, std::cos(angle) * 1.6f}, {0.0f, 1.0f, 0.0f},
                                  GATE_COLOR, 4);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::GATE, floor, 1.0f);
            }
            break;
        case MonsterAction::ARRIVE_POOF:
        case MonsterAction::LEAVE_POOF:
            effects.AddExplosion(event.p0 + FVec3{0.0f, kind == MonsterKind::GAZER ? 0.0f : 1.0f, 0.0f}, {0.55f, 0.5f, 0.6f},
                                 kind == MonsterKind::MAW || kind == MonsterKind::THUMPER ? 0.9f : 0.5f);
            for (int k = 0; k < 6; ++k)
            {
                const Float angle = static_cast<Float>(k) * 1.047f;
                effects.AddSparks(event.p0 + FVec3{0.0f, 0.8f, 0.0f}, {std::sin(angle), 0.5f, std::cos(angle)}, color, 5);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::POOF, event.p0, 1.0f);
            }
            break;
        case MonsterAction::WINDUP:
            if (kind == MonsterKind::MAW && !demo)
            {
                // Enraged by a hit: it roars and goes for whoever did it.
                sfx.PlayAt(Sound::GROWL, event.p0, 1.0f);
                for (int i = 0; i < MAX_PLAYERS; ++i)
                {
                    const Player &prey = world.players[i];
                    if (prey.active && prey.alive && math::GetLength(prey.move.position - event.p1) < 0.5f)
                    {
                        notices.emplace_back(IsLocal(i) ? std::string("THE MAW IS COMING FOR YOU!")
                                                        : "The Maw is after " + PlayerName(i),
                                             realTime);
                        if (IsLocal(i))
                        {
                            shake = std::max(shake, 0.3f);
                        }
                        break;
                    }
                }
                break;
            }
            if (!demo)
            {
                const Sound sound = kind == MonsterKind::GAZER ? Sound::CHARGE : kind == MonsterKind::BOOMER ? Sound::HISS : Sound::GROWL;
                sfx.PlayAt(sound, event.p0, 0.9f);
            }
            break;
        case MonsterAction::ATTACK:
            if (kind == MonsterKind::GAZER)
            {
                // The death ray.
                effects.AddBeam(event.p0, event.p1, {1.0f, 0.15f, 0.2f}, 0.28f, 0.45f);
                effects.AddBeam(event.p0, event.p1, {1.0f, 0.9f, 0.9f}, 0.08f, 0.35f);
                effects.AddSparks(event.p1, math::GetNormalized(event.p0 - event.p1 + FVec3{0.0f, 0.001f, 0.0f}),
                                  {1.0f, 0.3f, 0.2f}, 18);
                effects.AddExplosion(event.p1, {1.0f, 0.2f, 0.2f}, 0.35f);
                if (!demo)
                {
                    sfx.PlayAt(Sound::ZAP, event.p0, 1.0f);
                    sfx.PlayAt(Sound::ZAP, event.p1, 0.6f);
                }
            }
            else if (!demo)
            {
                sfx.PlayAt(Sound::BOING, event.p0, 1.0f);
            }
            break;
        case MonsterAction::LAND:
            effects.AddExplosion(event.p0 + FVec3{0.0f, 0.3f, 0.0f}, {0.35f, 1.0f, 0.3f}, 0.8f);
            for (int k = 0; k < 10; ++k)
            {
                const Float angle = static_cast<Float>(k) * 0.628f;
                effects.AddSparks(event.p0 + FVec3{0.0f, 0.2f, 0.0f}, {std::sin(angle), 0.4f, std::cos(angle)},
                                  {0.5f, 1.0f, 0.4f}, 6);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::THUMP, event.p0, 1.0f);
                const Float distance = math::GetLength(event.p0 - cameraEye);
                shake = std::max(shake, math::Clamp(1.0f - distance / 18.0f, 0.0f, 1.0f) * 0.7f);
            }
            break;
        case MonsterAction::DIE:
            if (kind == MonsterKind::MAW)
            {
                // The serpent bursts.
                effects.AddGibs(event.p0, FVec3{0.0f, 6.0f, 0.0f}, color, false, true);
                effects.AddGibs(event.p0 + FVec3{1.0f, 0.0f, 0.0f}, FVec3{3.0f, 5.0f, 0.0f}, color, false, true);
                effects.AddExplosion(event.p0, {0.9f, 0.25f, 0.4f}, 1.6f);
                if (!demo)
                {
                    shake = std::max(shake, 0.6f);
                    notices.emplace_back("THE MAW HAS BEEN SLAIN!", realTime);
                }
            }
            else if (kind == MonsterKind::GAZER)
            {
                effects.AddBloodHit(event.p0, event.p0 + FVec3{0.0f, 1.0f, 0.0f}, 120);
                effects.AddExplosion(event.p0, {1.0f, 0.95f, 0.9f}, 0.5f);
            }
            else if (kind == MonsterKind::THUMPER)
            {
                // Jelly everywhere.
                effects.AddExplosion(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, {0.4f, 1.0f, 0.35f}, 1.1f);
                for (int k = 0; k < 8; ++k)
                {
                    const Float angle = static_cast<Float>(k) * 0.785f;
                    effects.AddSparks(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, {std::sin(angle), 0.8f, std::cos(angle)},
                                      {0.45f, 1.0f, 0.4f}, 12);
                }
            }
            if (!demo && kind != MonsterKind::BOOMER)
            {
                sfx.PlayAt(Sound::SQUISH, event.p0, 1.0f);
                sfx.PlayAt(Sound::DEATH, event.p0, 0.8f);
            }
            break;
        }
        if (!demo && (action == MonsterAction::ARRIVE_GATE || action == MonsterAction::ARRIVE_POOF) &&
            LocalPlayer() != nullptr && math::GetLength(event.p0 - cameraEye) < 40.0f)
        {
            notices.emplace_back(std::string(MonsterName(kind)) + (kind == MonsterKind::BOOMER ? " have" : " has") +
                                     " come through",
                                 realTime);
        }
        break;
    }
    case EventType::LASER:
    {
        // Twin beams from the eyes to whatever they hit.
        const FVec3 color = PowerColor(PowerKind::LASER);
        FVec3 start = event.p0;
        if (IsLocal(event.a) && thirdPerson < 0.05f)
        {
            // From your own eyes it would be a dot: start it just under the view.
            start = start + FVec3{0.0f, -0.25f, 0.0f};
        }
        const FVec3 along = event.p1 - start;
        const FVec3 side =
            math::GetNormalized(math::GetCrossProduct(along, FVec3{0.0f, 1.0f, 0.0f}) + FVec3{0.001f, 0.0f, 0.0f}) * 0.07f;
        effects.AddBeam(start + side, event.p1, color, 0.12f, 0.35f);
        effects.AddBeam(start - side, event.p1, color, 0.12f, 0.35f);
        effects.AddBeam(start, event.p1, {1.0f, 1.0f, 1.0f}, 0.04f, 0.25f);
        effects.AddSparks(event.p1, math::GetNormalized(start - event.p1 + FVec3{0.0f, 0.001f, 0.0f}), color, 16);
        effects.AddExplosion(event.p1, color, 0.3f);
        if (!demo)
        {
            sfx.PlayAt(Sound::ZAP, event.p0, 1.0f);
            if (event.b != 255)
            {
                sfx.PlayAt(Sound::RAIL, event.p1, 0.6f);
            }
        }
        break;
    }
    case EventType::POWER:
    {
        const auto kind = static_cast<PowerKind>(event.b % static_cast<int>(PowerKind::COUNT));
        effects.AddSpawnColumn(event.p0, PowerColor(kind));
        effects.AddExplosion(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, PowerColor(kind), 0.5f);
        if (!demo && event.a != local && event.a < MAX_PLAYERS && LocalPlayer() != nullptr)
        {
            sfx.PlayAt(Sound::POWERUP, event.p0, 0.9f);
            notices.emplace_back(PlayerName(event.a) + " is " + (kind == PowerKind::METEOR ? "wearing METEOR BOOTS"
                                                                  : kind == PowerKind::OVERKILL ? "on OVERKILL"
                                                                                                : std::string("a ") + PowerName(kind)),
                                 realTime);
        }
        break;
    }
    case EventType::DROP:
    {
        const auto action = static_cast<DropAction>(event.c);
        const auto kind = static_cast<PickupKind>(event.b % static_cast<int>(PickupKind::COUNT));
        if (action == DropAction::LANDED)
        {
            effects.AddSparks(event.p0 + FVec3{0.0f, 0.1f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.8f, 0.7f, 0.5f}, 14);
            if (!demo)
            {
                sfx.PlayAt(Sound::CRATE, event.p0, 1.0f);
            }
        }
        else if (action == DropAction::EXPIRED)
        {
            effects.AddExplosion(event.p0 + FVec3{0.0f, 0.6f, 0.0f}, {0.55f, 0.5f, 0.6f}, 0.35f);
            if (!demo)
            {
                sfx.PlayAt(Sound::POOF, event.p0, 0.6f);
            }
        }
        else if (!demo && IsPowerPickup(kind) && LocalPlayer() != nullptr)
        {
            notices.emplace_back(std::string(PowerName(PowerOf(kind))) + " incoming!", realTime);
        }
        break;
    }
    case EventType::VOMIT:
    {
        // A green gush from the mouth.
        const FVec3 bile{0.5f, 0.85f, 0.15f};
        FVec3 mouth = event.p0 + event.p1 * 0.5f - FVec3{0.0f, 0.15f, 0.0f};
        if (IsLocal(event.a) && thirdPerson < 0.05f)
        {
            mouth = mouth + FVec3{0.0f, -0.3f, 0.0f} + event.p1 * 0.4f;
        }
        effects.AddSparks(mouth, event.p1, bile, 22);
        if (!demo)
        {
            sfx.PlayAt(Sound::VOMIT, event.p0, IsLocal(event.a) ? 0.8f : 0.75f);
        }
        break;
    }
    case EventType::INFECT:
    {
        const FVec3 green{0.45f, 1.0f, 0.3f};
        if (event.a < MAX_PLAYERS)
        {
            world.players[event.a].infected = true;
        }
        effects.AddPickupBurst(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, green);
        effects.AddSparks(event.p0 + FVec3{0.0f, 1.2f, 0.0f}, {0.0f, 1.0f, 0.0f}, green, 16);
        if (demo)
        {
            break;
        }
        sfx.PlayAt(Sound::GROAN, event.p0, IsLocal(event.a) ? 1.0f : 0.8f);
        const int by = event.b == 255 ? -1 : event.b;
        FeedEntry entry;
        entry.killer = by;
        entry.victim = event.a;
        entry.killerName = by >= 0 ? PlayerName(by) : std::string("THE OUTBREAK");
        entry.victimName = PlayerName(event.a);
        entry.killerColor = FVec3{0.45f, 1.0f, 0.3f};
        entry.victimColor = event.a < MAX_PLAYERS ? PlayerColor(world.players[event.a].colorIndex) : FVec3{1, 1, 1};
        entry.weapon = DamageSource::INFECTED;
        entry.time = realTime;
        feed.push_back(entry);
        while (feed.size() > 6)
        {
            feed.pop_front();
        }
        if (IsLocal(event.a))
        {
            banner = by < 0 ? Banner{"YOU ARE PATIENT ZERO", "Touch survivors to turn them. Fire to vomit and slow them down.",
                                     green, realTime + 4.0f}
                            : Banner{"YOU'VE BEEN INFECTED", PlayerName(by) + " got you. Now get the rest of them.",
                                     green, realTime + 4.0f};
            shake = std::max(shake, 0.5f);
            if (by >= 0 && by < MAX_PLAYERS && world.players[by].active)
            {
                // Caught: the zombie's face lunges into the camera, with a scream.
                jumpscareStart = realTime;
                jumpscareBy = by;
                banner.until = realTime + JUMPSCARE_SECONDS + 3.0f;
                sfx.Play(Sound::SCREAM, 1.0f);
                shake = 1.0f;
            }
        }
        else if (by < 0)
        {
            notices.emplace_back(PlayerName(event.a) + " is patient zero! RUN!", realTime);
        }
        else if (IsLocal(by))
        {
            notices.emplace_back("You infected " + PlayerName(event.a), realTime);
        }
        break;
    }
    case EventType::ROUND:
        world.match.survivorsWon = event.a == 1;
        if (!demo)
        {
            const Player *me = LocalPlayer();
            const Bool won = me != nullptr && me->infected != world.match.survivorsWon;
            sfx.Play(won ? Sound::AIRHORN : Sound::TROMBONE, 0.7f);
        }
        break;
    case EventType::SLIP:
    {
        const FVec3 color = GetWeaponDef(WeaponId::PEEL).color;
        effects.AddSparks(event.p0 + FVec3{0.0f, 0.15f, 0.0f}, {0.0f, 1.0f, 0.0f}, color, 10);
        if (demo)
        {
            break;
        }
        sfx.PlayAt(Sound::SLIP, event.p0, IsLocal(event.a) ? 0.9f : 0.7f);
        if (IsLocal(event.a))
        {
            notices.emplace_back(event.b == event.a || event.b >= MAX_PLAYERS
                                     ? std::string("You slipped on your own banana peel!")
                                     : "You slipped on " + PlayerName(event.b) + "'s banana peel!",
                                 realTime);
        }
        else if (IsLocal(event.b))
        {
            notices.emplace_back(PlayerName(event.a) + " slipped on your banana peel!", realTime);
        }
        break;
    }
    case EventType::RELEASE:
    {
        const auto weapon = static_cast<WeaponId>(event.b % WEAPON_COUNT);
        const FVec3 color = GetWeaponDef(weapon).color;
        FVec3 start = event.p0;
        if (IsLocal(event.a) && thirdPerson < 0.05f)
        {
            start = start + FVec3{0.0f, -0.25f, 0.0f};
        }
        if (weapon == WeaponId::GAZE)
        {
            // The Gazer's death ray, straight through everyone in line.
            effects.AddBeam(start, event.p1, color, 0.35f, 0.5f);
            effects.AddBeam(start, event.p1, {1.0f, 0.9f, 0.9f}, 0.1f, 0.4f);
            effects.AddSparks(event.p1, math::GetNormalized(start - event.p1 + FVec3{0.0f, 0.001f, 0.0f}), color, 18);
            effects.AddExplosion(event.p1, color, 0.35f);
            if (!demo)
            {
                sfx.PlayAt(Sound::ZAP, event.p0, 1.0f);
                sfx.PlayAt(Sound::ZAP, event.p1, 0.6f);
                if (IsLocal(event.a))
                {
                    shake = std::max(shake, 0.3f);
                }
            }
        }
        else
        {
            // SNAP: a ring of teeth closing in front of the biter.
            const FVec3 bite = start + (event.p1 - start) * 0.7f;
            for (int k = 0; k < 10; ++k)
            {
                const Float angle = static_cast<Float>(k) * 0.628f;
                effects.AddSparks(bite + FVec3{std::sin(angle) * 0.9f, std::cos(angle) * 0.9f, 0.0f}, {0.0f, 1.0f, 0.0f},
                                  {1.0f, 0.95f, 0.85f}, 3);
            }
            effects.AddExplosion(bite, color, 0.3f);
            if (!demo)
            {
                sfx.PlayAt(Sound::CHOMP, event.p1, 1.0f);
            }
            // A client lunges itself; the host already moved everyone else.
            if (IsLocal(event.a) && session.mode == net::SessionMode::CLIENT && event.a < MAX_PLAYERS)
            {
                Player &me = world.players[event.a];
                const FVec3 flat = math::GetNormalized(FVec3{event.p1.x - event.p0.x, 0.0f, event.p1.z - event.p0.z} +
                                                       FVec3{0.0f, 0.0f, 0.001f});
                me.move.velocity = me.move.velocity + flat * 9.0f + FVec3{0.0f, 2.0f, 0.0f};
                me.move.onGround = false;
            }
        }
        break;
    }
    case EventType::CONTACT:
    {
        const UInt8 style = event.b;
        if (style == 3)
        {
            // A Titan's ground pound.
            effects.AddExplosion(event.p0 + FVec3{0.0f, 0.2f, 0.0f}, PowerColor(PowerKind::TITAN), 1.0f);
            for (int k = 0; k < 16; ++k)
            {
                const Float angle = static_cast<Float>(k) * 0.3927f;
                effects.AddSparks(event.p0 + FVec3{std::sin(angle) * 1.5f, 0.15f, std::cos(angle) * 1.5f},
                                  {std::sin(angle), 0.3f, std::cos(angle)}, {0.8f, 0.7f, 0.5f}, 6);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::THUMP, event.p0, 1.0f);
                sfx.PlayAt(Sound::SLAM, event.p0, 0.8f);
                const Float distance = math::GetLength(event.p0 - cameraEye);
                shake = std::max(shake, math::Clamp(1.0f - distance / 25.0f, 0.0f, 1.0f) * 0.8f);
            }
            break;
        }
        if (style == 0)
        {
            effects.AddExplosion(event.p0 + FVec3{0.0f, 0.2f, 0.0f}, {0.6f, 0.5f, 0.4f}, 0.5f);
        }
        if (!demo)
        {
            sfx.PlayAt(style == 0 ? Sound::SQUISH : style == 1 ? Sound::SLAM : Sound::GULP, event.p0, 1.0f);
            if (style == 0)
            {
                sfx.PlayAt(Sound::THUMP, event.p0, 0.6f);
            }
        }
        break;
    }
    default:
        break;
    }
}

void GameScene::UpdateMonsters(const Float delta_seconds)
{
    const Float blend = std::min(1.0f, delta_seconds * 14.0f);
    for (Monster &monster : world.monsters)
    {
        if (math::GetLength(monster.move.position - monster.renderPosition) > 5.0f)
        {
            monster.renderPosition = monster.move.position;
        }
        monster.renderPosition = math::GetLerp(monster.renderPosition, monster.move.position, blend);
        monster.renderYaw =
            math::GetWrappedAngle(monster.renderYaw + math::GetWrappedAngle(monster.yaw - monster.renderYaw) * blend);
    }
    // Power-ups trail sparks.
    for (const Player &player : world.players)
    {
        if (!player.active || !player.alive || player.power == PowerKind::NONE || effectsTrailToggle)
        {
            continue;
        }
        const FVec3 color = PowerColor(player.power);
        if (player.power == PowerKind::RAMPAGE && LengthXZ(player.move.velocity) > 4.0f)
        {
            effects.AddSparks(player.renderPosition + FVec3{0.0f, 0.4f, 0.0f}, math::GetNormalized(-player.move.velocity + FVec3{0.0f, 0.5f, 0.0f}),
                              color, 2);
        }
        else if (player.power == PowerKind::METEOR)
        {
            effects.AddSparks(player.renderPosition + FVec3{0.0f, 0.1f, 0.0f}, {0.0f, 0.3f, 0.0f}, color, 1);
        }
        else if (player.power == PowerKind::GLUTTON)
        {
            const Float angle = realTime * 5.0f;
            effects.AddSparks(player.renderPosition + FVec3{std::sin(angle) * 4.0f, 1.0f, std::cos(angle) * 4.0f},
                              {-std::sin(angle), 0.0f, -std::cos(angle)}, color, 1);
        }
    }
}

void GameScene::DrawGate(const FVec3 &center, const Float open, const FVec3 &color)
{
    if (open <= 0.01f)
    {
        return;
    }
    const Float radius = 1.8f * open;
    const FVec3 at = center + FVec3{0.0f, 0.04f, 0.0f};
    // A black hole in the floor ringed with spinning runes, light pouring up out of it.
    renderer.DrawShape(MeshShape::SPHERE, at, {radius * 2.0f, 0.03f, radius * 2.0f}, {0.01f, 0.0f, 0.02f}, 0.0f);
    renderer.DrawShape(MeshShape::SPHERE, at + FVec3{0.0f, 0.01f, 0.0f}, {radius * 1.5f, 0.035f, radius * 1.5f}, color * 0.35f,
                       1.0f, realTime * 2.0f);
    renderer.DrawShape(MeshShape::SPHERE, at + FVec3{0.0f, 0.02f, 0.0f}, {radius * 0.8f, 0.04f, radius * 0.8f},
                       {0.02f, 0.0f, 0.04f}, 0.0f);
    constexpr int RUNES = 14;
    for (int k = 0; k < RUNES; ++k)
    {
        const Float angle = static_cast<Float>(k) * (6.2831853f / RUNES) + realTime * 1.4f;
        const FVec3 rune = at + FVec3{std::sin(angle) * radius, 0.06f + 0.05f * std::sin(realTime * 6.0f + static_cast<Float>(k)),
                                      std::cos(angle) * radius};
        renderer.DrawShape(MeshShape::CUBE, rune, {0.14f, 0.06f, 0.3f}, color, 1.0f, angle);
    }
    // Motes spiralling up out of it.
    for (int k = 0; k < 8; ++k)
    {
        const Float fk = static_cast<Float>(k);
        const Float phase = std::fmod(realTime * 0.8f + fk * 0.125f, 1.0f);
        const Float angle = fk * 0.785f + phase * 4.0f;
        const FVec3 mote = at + FVec3{std::sin(angle) * radius * (1.0f - phase * 0.6f), phase * 3.5f,
                                      std::cos(angle) * radius * (1.0f - phase * 0.6f)};
        renderer.DrawShape(MeshShape::SPHERE, mote, FVec3{0.1f, 0.1f, 0.1f} * (1.0f - phase), color, 1.0f);
    }
    renderer.DrawGlow(at + FVec3{0.0f, 0.6f, 0.0f}, radius * 1.6f, color, 0.3f * open);
    renderer.AddLight(DynamicLight{at + FVec3{0.0f, 1.0f, 0.0f}, color * 2.0f * open, 7.0f});
}

void GameScene::DrawMonsters()
{
    for (const Monster &monster : world.monsters)
    {
        const Float presence = World::MonsterPresence(monster);
        if (presence <= 0.0f)
        {
            continue;
        }
        FVec3 at = monster.renderPosition;
        Float size = 1.0f;
        if (monster.phase != MonsterPhase::ACTIVE)
        {
            if (monster.gate)
            {
                // Rising out of (or sinking into) a gate in the floor.
                FVec3 floor = at;
                RayHit hit;
                if (world.arena.RayCast(at + FVec3{0.0f, 0.3f, 0.0f}, {0.0f, -1.0f, 0.0f}, 12.0f, hit))
                {
                    floor = at + FVec3{0.0f, 0.3f - hit.distance, 0.0f};
                }
                const Float height = monster.kind == MonsterKind::GAZER ? at.y - floor.y + 1.0f
                                     : monster.kind == MonsterKind::THUMPER ? 2.4f
                                                                            : 1.2f;
                at.y -= (1.0f - presence) * height;
                DrawGate(floor, std::min(1.0f, std::sin(presence * math::PI) * 2.0f + 0.15f) *
                                    (monster.kind == MonsterKind::THUMPER ? 1.0f : 0.75f),
                         GATE_COLOR);
            }
            else
            {
                size = presence;
            }
        }
        switch (monster.kind)
        {
        case MonsterKind::GAZER:
            DrawGazer(monster, at, size);
            break;
        case MonsterKind::BOOMER:
            DrawBoomer(monster, at, size);
            break;
        case MonsterKind::THUMPER:
            DrawThumper(monster, at, size);
            break;
        default:
            break;
        }
    }
}

void GameScene::DrawGazer(const Monster &monster, const FVec3 &at, const Float size)
{
    const Float charge = math::Clamp(monster.windup / 1.1f, 0.0f, 1.0f);
    FVec3 look = monster.aim - at;
    if (math::GetLength(look) < 0.1f)
    {
        look = ForwardXZ(monster.renderYaw);
    }
    Float yaw = 0.0f;
    Float pitch = 0.0f;
    math::GetYawPitchFromDirection(look, yaw, pitch);
    const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
    const Float bob = 0.12f * std::sin(realTime * 2.2f + static_cast<Float>(monster.id));
    const FVec3 center = at + FVec3{0.0f, bob, 0.0f};
    const Float r = 0.75f * size;
    const SurfaceStyle wet{0.9f, 1.0f};
    // The eyeball, its iris (red and wide open while charging) and pupil.
    renderer.DrawShape(MeshShape::SPHERE, center, FVec3{2.0f, 2.0f, 2.0f} * r, {0.92f, 0.88f, 0.85f}, 0.1f, yaw, pitch, 0.0f, wet);
    // Bloodshot veins.
    for (int k = 0; k < 5; ++k)
    {
        const Float angle = static_cast<Float>(k) * 1.256f;
        const FVec3 vein = center + (FVec3{std::sin(angle + yaw) * 0.6f, std::cos(angle) * 0.6f, 0.0f} - forward * 0.75f) * r;
        renderer.DrawShape(MeshShape::CUBE, vein, FVec3{0.04f, 0.04f, 0.9f} * r, {0.7f, 0.08f, 0.1f}, 0.2f, yaw + angle, pitch);
    }
    const FVec3 iris_color = math::GetLerp(FVec3{0.25f, 0.85f, 0.4f}, FVec3{1.0f, 0.1f, 0.1f}, charge);
    renderer.DrawShape(MeshShape::SPHERE, center + forward * (0.82f * r), FVec3{1.0f, 1.0f, 0.3f} * r, iris_color,
                       0.5f + 0.5f * charge, yaw, pitch);
    const Float pupil = (0.45f - 0.25f * charge) * r;
    renderer.DrawShape(MeshShape::SPHERE, center + forward * (0.95f * r), {pupil, pupil, 0.12f * r}, {0.01f, 0.01f, 0.01f}, 0.0f,
                       yaw, pitch);
    // Eyelids that squint as it charges.
    for (int side = -1; side <= 1; side += 2)
    {
        const Float lid = 0.95f - 0.35f * charge;
        renderer.DrawShape(MeshShape::SPHERE, center + FVec3{0.0f, static_cast<Float>(side) * lid * r, 0.0f} - forward * (0.1f * r),
                           FVec3{2.05f, 0.5f, 2.05f} * r, {0.45f, 0.12f, 0.2f}, 0.0f, yaw, pitch, 0.0f, wet);
    }
    // Dangling tentacles.
    for (int k = 0; k < 5; ++k)
    {
        const Float fk = static_cast<Float>(k);
        const Float angle = fk * 1.256f + realTime * 0.4f;
        FVec3 previous = center + FVec3{std::sin(angle) * 0.4f, -0.7f, std::cos(angle) * 0.4f} * r;
        for (int j = 1; j <= 4; ++j)
        {
            const Float fj = static_cast<Float>(j);
            const FVec3 next = previous + FVec3{std::sin(realTime * 3.0f + fk + fj) * 0.12f, -0.35f, std::cos(realTime * 2.5f + fk * 2.0f + fj) * 0.12f} * size;
            renderer.DrawLimb(MeshShape::CUBE, previous, next, FVec2{0.12f, 0.12f} * (size * (1.2f - fj * 0.2f)), 0.0f,
                              {0.4f, 0.1f, 0.18f}, 0.0f, wet);
            previous = next;
        }
    }
    renderer.DrawGlow(center + forward * r, (0.8f + 1.6f * charge) * size, {1.0f, 0.2f, 0.2f}, 0.2f + 0.5f * charge);
    if (charge > 0.0f)
    {
        // A thin targeting beam that thickens as the shot builds.
        const Float flicker = 0.5f + 0.5f * std::sin(realTime * 40.0f);
        // Stop a little short so the beam never ends inside the target's own camera.
        const FVec3 start = center + forward * r;
        const Float length = std::max(0.0f, math::GetLength(monster.aim - start) - 0.6f);
        renderer.DrawBeam(start, start + forward * length, 0.015f + 0.04f * charge * flicker, {1.0f, 0.15f, 0.15f}, 1.0f);
    }
}

void GameScene::DrawBoomer(const Monster &monster, const FVec3 &at, const Float size)
{
    const Float fuse = math::Clamp(monster.windup / 0.6f, 0.0f, 1.0f);
    const Float yaw = monster.renderYaw;
    const FVec3 forward = ForwardXZ(yaw);
    const FVec3 right = RightXZ(yaw);
    const Float speed = LengthXZ(monster.move.velocity);
    const Float stride = std::sin(realTime * 18.0f + static_cast<Float>(monster.id)) * math::Clamp(speed / 6.0f, 0.0f, 1.0f);
    // Swells and flashes as the fuse runs out.
    const Float swell = (1.0f + 0.35f * fuse * fuse + 0.05f * std::sin(realTime * 50.0f) * fuse) * size;
    const Bool flash = fuse > 0.0f && std::sin(realTime * (20.0f + 40.0f * fuse)) > 0.0f;
    const FVec3 body_color = flash ? FVec3{1.0f, 0.2f, 0.1f} : FVec3{0.1f, 0.1f, 0.12f};
    const FVec3 body = at + FVec3{0.0f, (0.55f + 0.05f * std::fabs(stride)) * size, 0.0f};
    renderer.DrawShape(MeshShape::SPHERE, body, FVec3{0.85f, 0.8f, 0.85f} * swell, body_color, flash ? 1.0f : 0.0f, yaw,
                       0.0f, stride * 0.15f, SurfaceStyle{0.9f, 1.0f});
    // A red band, angry eyes and a grin.
    renderer.DrawShape(MeshShape::SPHERE, body, FVec3{0.87f, 0.12f, 0.87f} * swell, {0.9f, 0.15f, 0.1f}, 0.3f, yaw);
    for (int side = -1; side <= 1; side += 2)
    {
        const FVec3 eye = body + (forward * 0.36f + right * (0.14f * static_cast<Float>(side)) + FVec3{0.0f, 0.12f, 0.0f}) * swell;
        renderer.DrawShape(MeshShape::SPHERE, eye, FVec3{0.13f, 0.13f, 0.08f} * swell, {1.0f, 0.95f, 0.3f}, 1.0f, yaw);
        renderer.DrawShape(MeshShape::CUBE, eye + FVec3{0.0f, 0.09f, 0.0f} * swell, FVec3{0.16f, 0.03f, 0.04f} * swell,
                           {0.0f, 0.0f, 0.0f}, 0.0f, yaw, 0.0f, 0.4f * static_cast<Float>(side));
    }
    renderer.DrawShape(MeshShape::CUBE, body + (forward * 0.38f - FVec3{0.0f, 0.12f, 0.0f}) * swell, FVec3{0.26f, 0.05f, 0.04f} * swell,
                       {1.0f, 0.95f, 0.85f}, 0.6f, yaw);
    // Stubby running legs.
    for (int side = -1; side <= 1; side += 2)
    {
        const Float swing = stride * static_cast<Float>(side) * 0.25f;
        const FVec3 foot = at + (right * (0.2f * static_cast<Float>(side)) + forward * swing + FVec3{0.0f, 0.06f, 0.0f}) * size;
        renderer.DrawShape(MeshShape::CUBE, foot, FVec3{0.14f, 0.12f, 0.22f} * size, {0.05f, 0.05f, 0.06f}, 0.0f, yaw);
    }
    // The fuse, sparking.
    const FVec3 tip = body + FVec3{0.0f, 0.55f, -0.05f} * swell;
    renderer.DrawBeam(body + FVec3{0.0f, 0.35f, 0.0f} * swell, tip, 0.04f * size, {0.6f, 0.5f, 0.35f}, 0.0f);
    renderer.DrawShape(MeshShape::SPHERE, tip, FVec3{0.1f, 0.1f, 0.1f} * size, {1.0f, 0.8f, 0.3f}, 1.0f);
    renderer.DrawGlow(tip, (0.4f + 0.3f * std::sin(realTime * 35.0f + static_cast<Float>(monster.id)) + fuse) * size,
                      {1.0f, 0.55f, 0.15f}, 0.6f);
}

void GameScene::DrawThumper(const Monster &monster, const FVec3 &at, const Float size)
{
    const Float crouch = math::Clamp(monster.windup / 0.45f, 0.0f, 1.0f);
    // Squash while crouching, stretch while flying, wobble while sitting.
    Float squash = 1.0f - 0.35f * crouch * crouch;
    if (monster.airborne)
    {
        squash = 1.25f;
    }
    squash += 0.04f * std::sin(realTime * 7.0f + static_cast<Float>(monster.id));
    const Float wide = 1.0f / std::sqrt(squash);
    const Float edge = 2.2f * size;
    const FVec3 dims{edge * wide, edge * squash, edge * wide};
    const FVec3 center = at + FVec3{0.0f, dims.y * 0.5f, 0.0f};
    const Float yaw = monster.renderYaw;
    const FVec3 forward = ForwardXZ(yaw);
    const FVec3 right = RightXZ(yaw);
    const FVec3 green{0.25f, 0.85f, 0.25f};
    const SurfaceStyle jelly{1.0f, 1.0f};
    renderer.DrawShape(MeshShape::CUBE, center, dims, green * 0.8f, 0.25f, yaw, 0.0f, 0.0f, jelly);
    // Something half-digested floating inside.
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.15f, -0.1f, -0.2f} * edge, FVec3{0.3f, 0.2f, 0.25f} * edge,
                       {0.6f, 0.55f, 0.5f}, 0.0f, realTime * 0.3f, 0.5f, 0.2f);
    // Face: two big eyes and a wide mouth.
    const FVec3 face = center + forward * (dims.z * 0.5f + 0.02f);
    for (int side = -1; side <= 1; side += 2)
    {
        const FVec3 eye = face + right * (0.25f * edge * static_cast<Float>(side)) + FVec3{0.0f, 0.18f * dims.y, 0.0f};
        renderer.DrawShape(MeshShape::SPHERE, eye, FVec3{0.32f, 0.32f, 0.12f} * edge, {0.97f, 0.97f, 0.95f}, 0.2f, yaw);
        renderer.DrawShape(MeshShape::SPHERE, eye + forward * (0.04f * edge), FVec3{0.14f, 0.14f, 0.06f} * edge,
                           {0.02f, 0.02f, 0.02f}, 0.0f, yaw);
    }
    const Float mouth = monster.airborne ? 0.22f : 0.08f + 0.1f * crouch;
    renderer.DrawShape(MeshShape::CUBE, face - FVec3{0.0f, 0.15f * dims.y, 0.0f}, FVec3{0.6f, mouth, 0.06f} * edge,
                       {0.15f, 0.02f, 0.05f}, 0.0f, yaw);
    renderer.DrawGlow(center, edge * 0.9f, green, 0.12f);
    // A shadow that grows as it comes down.
    RayHit ground;
    if (world.arena.RayCast(at + FVec3{0.0f, 0.2f, 0.0f}, {0.0f, -1.0f, 0.0f}, 30.0f, ground))
    {
        renderer.DrawDecal(MeshShape::DISC, at - FVec3{0.0f, ground.distance - 0.22f, 0.0f}, {0.0f, 1.0f, 0.0f},
                           edge * 1.4f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.6f);
    }
}

void GameScene::DrawDrops()
{
    for (const Drop &drop : world.drops)
    {
        const Float height = World::DropHeight(drop);
        const FVec3 color = PickupColor(drop.kind);
        const FVec3 base = drop.landing + FVec3{0.0f, height, 0.0f};
        const Float left = drop.sky / DROP_FALL_SPEED + DROP_LIFETIME - drop.age;
        // Blink out in the last few seconds.
        if (left < 5.0f && std::sin(realTime * (8.0f + (5.0f - left) * 4.0f)) < -0.3f)
        {
            continue;
        }
        const Float turn = realTime * 1.8f;
        FVec3 icon;
        if (IsMonsterGun(drop.kind))
        {
            // A dead monster's gun: hovering where it fell, glowing in the monster's colour.
            const Float pulse = 0.5f + 0.5f * std::sin(realTime * 4.0f + static_cast<Float>(drop.id));
            icon = drop.landing + FVec3{0.0f, 1.0f + 0.15f * std::sin(realTime * 2.2f + static_cast<Float>(drop.id)), 0.0f};
            renderer.DrawDecal(MeshShape::DISC, drop.landing + FVec3{0.0f, 0.04f, 0.0f}, {0.0f, 1.0f, 0.0f}, 1.6f, realTime,
                               color * 0.7f, 0.3f);
            renderer.DrawBeam(drop.landing, drop.landing + FVec3{0.0f, 6.0f, 0.0f}, 0.06f + 0.04f * pulse, color, 1.0f);
            renderer.DrawGlow(icon, 1.4f + 0.3f * pulse, color, 0.3f);
            renderer.AddLight(DynamicLight{icon, color * (1.5f + pulse), 6.0f});
        }
        else if (IsPowerPickup(drop.kind))
        {
            // Power-ups look nothing like the gun crates: a blazing orb on a pillar of light
            // that reaches the sky, so they can be spotted from anywhere in the arena.
            const Float pulse = 0.5f + 0.5f * std::sin(realTime * 5.0f + static_cast<Float>(drop.id));
            icon = base + FVec3{0.0f, 1.3f + 0.2f * std::sin(realTime * 2.0f + static_cast<Float>(drop.id)), 0.0f};
            renderer.DrawBeam(drop.landing, drop.landing + FVec3{0.0f, 60.0f, 0.0f}, 0.25f + 0.15f * pulse, color, 1.0f);
            renderer.DrawBeam(drop.landing, drop.landing + FVec3{0.0f, 60.0f, 0.0f}, 0.08f, {1.0f, 1.0f, 1.0f}, 1.0f);
            // A spinning ring of runes on the floor where it is (or will be).
            const FVec3 floor = drop.landing + FVec3{0.0f, 0.05f, 0.0f};
            renderer.DrawDecal(MeshShape::DISC, floor, {0.0f, 1.0f, 0.0f}, 2.4f, realTime, color * 0.8f, 0.3f);
            for (int k = 0; k < 10; ++k)
            {
                const Float angle = static_cast<Float>(k) * 0.628f + realTime * 2.0f;
                renderer.DrawShape(MeshShape::CUBE, floor + FVec3{std::sin(angle) * 1.8f, 0.08f, std::cos(angle) * 1.8f},
                                   {0.18f, 0.08f, 0.35f}, color, 1.0f, angle);
            }
            // The orb: a see-through shell with the power's emblem inside, sparks circling it.
            renderer.DrawGlow(icon, 1.6f + 0.4f * pulse, color, 0.55f);
            renderer.DrawGlow(icon, 3.2f, color, 0.15f + 0.1f * pulse);
            for (int k = 0; k < 6; ++k)
            {
                const Float angle = static_cast<Float>(k) * 1.047f + realTime * 3.0f;
                const Float tilt = std::sin(angle * 2.0f + realTime) * 0.5f;
                renderer.DrawShape(MeshShape::SPHERE, icon + FVec3{std::sin(angle) * 1.1f, tilt, std::cos(angle) * 1.1f},
                                   {0.12f, 0.12f, 0.12f}, {1.0f, 1.0f, 1.0f}, 1.0f);
            }
            renderer.AddLight(DynamicLight{icon, color * (2.5f + 1.5f * pulse), 10.0f});
        }
        else
        {
            const Float sway = height > 0.0f ? 0.15f * std::sin(realTime * 2.0f + static_cast<Float>(drop.id)) : 0.0f;
            const FVec3 crate = base + FVec3{0.0f, 0.45f, 0.0f};
            const Float spin = height > 0.0f ? sway : 0.3f * static_cast<Float>(drop.id);
            // A wooden crate with glowing straps in the colour of the gun inside.
            renderer.DrawShape(MeshShape::CUBE, crate, {0.9f, 0.9f, 0.9f}, {0.5f, 0.34f, 0.18f}, 0.0f, spin, 0.0f, sway);
            renderer.DrawShape(MeshShape::CUBE, crate, {0.94f, 0.16f, 0.94f}, color, 1.0f, spin, 0.0f, sway);
            renderer.DrawShape(MeshShape::CUBE, crate, {0.16f, 0.94f, 0.94f}, color * 0.8f, 1.0f, spin, 0.0f, sway);
            if (height > 0.0f)
            {
                // Under a parachute, with a beacon of light down to where it will land.
                const FVec3 canopy = crate + FVec3{0.0f, 2.4f, 0.0f};
                renderer.DrawShape(MeshShape::SPHERE, canopy, {2.6f, 1.1f, 2.6f}, color * 0.7f, 0.3f, realTime * 0.5f, 0.0f, sway);
                for (int k = 0; k < 4; ++k)
                {
                    const Float angle = static_cast<Float>(k) * 1.571f + 0.785f;
                    renderer.DrawBeam(crate + FVec3{0.0f, 0.4f, 0.0f},
                                      canopy + FVec3{std::sin(angle) * 1.1f, -0.2f, std::cos(angle) * 1.1f}, 0.015f,
                                      {0.9f, 0.9f, 0.85f}, 0.3f);
                }
                renderer.DrawBeam(drop.landing, crate, 0.08f, color, 1.0f);
                renderer.DrawDecal(MeshShape::DISC, drop.landing + FVec3{0.0f, 0.03f, 0.0f}, {0.0f, 1.0f, 0.0f}, 1.4f,
                                   realTime, color * 0.6f, 0.2f);
                continue;
            }
            // Landed: a hologram of the gun inside spins over it.
            icon = crate + FVec3{0.0f, 1.1f + 0.12f * std::sin(realTime * 2.5f + static_cast<Float>(drop.id)), 0.0f};
            renderer.DrawGlow(icon, 1.3f, color, 0.25f);
        }
        switch (drop.kind)
        {
        case PickupKind::WEAPON_BEES:
            DrawWeaponModel(WeaponId::BEES, icon, turn, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_ANVIL:
            DrawWeaponModel(WeaponId::ANVIL, icon, turn, 0.0f, 2.2f);
            break;
        case PickupKind::WEAPON_POLYMORPH:
            DrawWeaponModel(WeaponId::POLYMORPH, icon, turn, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_BOWLING:
            DrawWeaponModel(WeaponId::BOWLING, icon, turn, 0.0f, 1.8f);
            break;
        case PickupKind::WEAPON_RECTIFIER:
            DrawWeaponModel(WeaponId::RECTIFIER, icon, turn, 0.0f, 2.2f);
            break;
        case PickupKind::WEAPON_GAZE:
            DrawWeaponModel(WeaponId::GAZE, icon, turn, 0.0f, 2.4f);
            break;
        case PickupKind::WEAPON_BUDDY:
            DrawWeaponModel(WeaponId::BUDDY, icon, turn, 0.0f, 2.4f);
            break;
        case PickupKind::WEAPON_JELLY:
            DrawWeaponModel(WeaponId::JELLY, icon, turn, 0.0f, 2.4f);
            break;
        case PickupKind::POWER_TITAN:
            // A crown.
            renderer.DrawShape(MeshShape::CUBE, icon, {0.6f, 0.2f, 0.6f}, color, 1.0f, turn);
            for (int k = 0; k < 4; ++k)
            {
                const Float angle = turn + static_cast<Float>(k) * 1.571f;
                renderer.DrawShape(MeshShape::CUBE, icon + FVec3{std::sin(angle) * 0.26f, 0.22f, std::cos(angle) * 0.26f},
                                   {0.1f, 0.25f, 0.1f}, color, 1.0f, angle + 0.785f);
            }
            break;
        case PickupKind::POWER_RAMPAGE:
            // A charging horned skull.
            renderer.DrawShape(MeshShape::SPHERE, icon, {0.5f, 0.5f, 0.5f}, color, 0.8f, turn);
            for (int side = -1; side <= 1; side += 2)
            {
                renderer.DrawShape(MeshShape::CUBE, icon + RightXZ(turn) * (0.32f * static_cast<Float>(side)) + FVec3{0.0f, 0.25f, 0.0f},
                                   {0.1f, 0.4f, 0.1f}, {1.0f, 0.95f, 0.85f}, 0.6f, turn, 0.0f, 0.5f * static_cast<Float>(side));
            }
            break;
        case PickupKind::POWER_OVERKILL:
            // A big pink x10.
            renderer.DrawShape(MeshShape::CUBE, icon, {0.12f, 0.6f, 0.12f}, color, 1.0f, turn, 0.0f, 0.785f);
            renderer.DrawShape(MeshShape::CUBE, icon, {0.12f, 0.6f, 0.12f}, color, 1.0f, turn, 0.0f, -0.785f);
            break;
        case PickupKind::POWER_LASER:
            // A pair of glaring eyes shooting beams.
            for (int side = -1; side <= 1; side += 2)
            {
                const FVec3 eye = icon + RightXZ(turn) * (0.2f * static_cast<Float>(side));
                renderer.DrawShape(MeshShape::SPHERE, eye, {0.3f, 0.3f, 0.3f}, {1.0f, 1.0f, 1.0f}, 0.6f, turn);
                renderer.DrawShape(MeshShape::SPHERE, eye + ForwardXZ(turn) * 0.13f, {0.14f, 0.14f, 0.08f}, color, 1.0f, turn);
                renderer.DrawBeam(eye + ForwardXZ(turn) * 0.15f, eye + ForwardXZ(turn) * 0.9f, 0.04f, color, 1.0f);
            }
            break;
        case PickupKind::POWER_GLUTTON:
            renderer.DrawShape(MeshShape::SPHERE, icon, {0.6f, 0.6f, 0.6f}, color, 0.6f, turn);
            renderer.DrawShape(MeshShape::SPHERE, icon + ForwardXZ(turn) * 0.24f, {0.35f, 0.2f, 0.2f}, {0.05f, 0.0f, 0.05f}, 0.0f, turn);
            break;
        case PickupKind::POWER_MAW:
            DrawMawHead(icon, turn, 0.0f, 2.6f);
            break;
        case PickupKind::POWER_METEOR:
            for (int side = -1; side <= 1; side += 2)
            {
                renderer.DrawShape(MeshShape::CUBE, icon + RightXZ(turn) * (0.15f * static_cast<Float>(side)),
                                   {0.2f, 0.35f, 0.3f}, {0.3f, 0.2f, 0.15f}, 0.0f, turn);
                renderer.DrawShape(MeshShape::SPHERE, icon + RightXZ(turn) * (0.15f * static_cast<Float>(side)) - FVec3{0.0f, 0.22f, 0.0f},
                                   {0.25f, 0.15f, 0.35f}, color, 1.0f, turn);
            }
            break;
        default:
            break;
        }
    }
}

void GameScene::DrawAnvil(const FVec3 &center, const Float yaw)
{
    const FVec3 iron{0.22f, 0.23f, 0.26f};
    const SurfaceStyle metal{0.8f, 1.0f};
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, -0.35f, 0.0f}, {0.7f, 0.2f, 0.5f}, iron, 0.0f, yaw, 0.0f, 0.0f, metal);
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, -0.1f, 0.0f}, {0.35f, 0.35f, 0.3f}, iron, 0.0f, yaw, 0.0f, 0.0f, metal);
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, 0.18f, 0.0f}, {1.0f, 0.25f, 0.45f}, iron * 1.2f, 0.0f, yaw, 0.0f, 0.0f, metal);
    renderer.DrawShape(MeshShape::CUBE, center + ForwardXZ(yaw + 1.571f) * 0.6f + FVec3{0.0f, 0.2f, 0.0f}, {0.35f, 0.16f, 0.25f},
                       iron * 1.2f, 0.0f, yaw, 0.0f, 0.0f, metal);
    // "1 TON" in red paint.
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, -0.1f, 0.0f}, {0.36f, 0.12f, 0.31f}, {0.8f, 0.1f, 0.1f}, 0.2f, yaw);
}

void GameScene::DrawChicken(const Player &player)
{
    // Polymorphed: a big, panicked chicken wearing a little band in its owner's colour.
    const FVec3 base = player.renderPosition;
    const Float yaw = player.renderYaw;
    const FVec3 forward = ForwardXZ(yaw);
    const FVec3 right = RightXZ(yaw);
    const FVec3 up{0.0f, 1.0f, 0.0f};
    const FVec3 white{0.97f, 0.95f, 0.9f};
    const Float speed = LengthXZ(player.move.velocity);
    const Float step = std::sin(player.walkPhase * 3.0f) * math::Clamp(speed / 5.0f, 0.0f, 1.0f);
    const Float hop = std::fabs(step) * 0.08f;
    const FVec3 body = base + up * (0.62f + hop);
    renderer.DrawDecal(MeshShape::DISC, base + FVec3{0.0f, 0.03f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.9f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.6f);
    renderer.DrawShape(MeshShape::SPHERE, body, {0.75f, 0.68f, 0.95f}, white, 0.1f, yaw, -0.15f);
    renderer.DrawShape(MeshShape::SPHERE, body - forward * 0.42f + up * 0.18f, {0.3f, 0.4f, 0.25f}, white * 0.95f, 0.1f, yaw, 0.6f);
    const FVec3 head = body + forward * 0.36f + up * 0.42f;
    renderer.DrawShape(MeshShape::SPHERE, head, {0.38f, 0.42f, 0.38f}, white, 0.1f, yaw);
    renderer.DrawShape(MeshShape::CUBE, head + up * 0.24f, {0.07f, 0.16f, 0.22f}, {0.95f, 0.15f, 0.12f}, 0.3f, yaw);
    renderer.DrawShape(MeshShape::CUBE, head + forward * 0.22f, {0.1f, 0.07f, 0.16f}, {1.0f, 0.7f, 0.1f}, 0.3f, yaw);
    renderer.DrawShape(MeshShape::CUBE, head + forward * 0.13f - up * 0.15f, {0.06f, 0.13f, 0.06f}, {0.95f, 0.15f, 0.12f}, 0.3f, yaw);
    for (int side = -1; side <= 1; side += 2)
    {
        const FVec3 eye = head + forward * 0.15f + right * (0.12f * static_cast<Float>(side)) + up * 0.06f;
        renderer.DrawShape(MeshShape::SPHERE, eye, {0.08f, 0.08f, 0.04f}, {0.02f, 0.02f, 0.02f}, 0.0f, yaw);
    }
    // The owner's colour, so you know who you're chasing.
    renderer.DrawShape(MeshShape::CUBE, head - up * 0.2f, {0.3f, 0.06f, 0.3f}, PlayerColor(player.colorIndex), 1.0f, yaw);
    const Float flap = std::sin(realTime * (speed > 1.0f ? 24.0f : 6.0f)) * (speed > 1.0f || !player.move.onGround ? 0.9f : 0.2f);
    for (int side = -1; side <= 1; side += 2)
    {
        const Float s = static_cast<Float>(side);
        renderer.DrawShape(MeshShape::CUBE, body + right * (0.4f * s) + up * 0.08f, {0.08f, 0.4f, 0.55f}, white * 0.9f, 0.1f, yaw,
                           0.0f, flap * s);
        const FVec3 foot = base + right * (0.16f * s) + forward * (step * s * 0.2f);
        renderer.DrawLimb(MeshShape::CUBE, body - up * 0.25f + right * (0.16f * s), foot + up * 0.06f, {0.05f, 0.05f}, yaw,
                          {1.0f, 0.65f, 0.1f}, 0.2f);
        renderer.DrawShape(MeshShape::CUBE, foot + forward * 0.06f + up * 0.03f, {0.18f, 0.04f, 0.22f}, {1.0f, 0.65f, 0.1f}, 0.2f, yaw);
    }
}

void GameScene::DrawPowerEffects(const Player &player)
{
    if (player.power == PowerKind::NONE)
    {
        return;
    }
    const FVec3 color = PowerColor(player.power);
    const Float k = player.power == PowerKind::TITAN ? TITAN_SCALE : 1.0f;
    const FVec3 base = player.renderPosition;
    const FVec3 chest = base + FVec3{0.0f, 1.1f * k, 0.0f};
    const Float pulse = 0.5f + 0.5f * std::sin(realTime * 6.0f);
    // Blinking out in the last two seconds.
    if (player.powerTimer < 2.0f && std::sin(realTime * 25.0f) < 0.0f)
    {
        return;
    }
    switch (player.power)
    {
    case PowerKind::TITAN:
    {
        // A golden crown.
        const FVec3 crown = base + FVec3{0.0f, 2.0f * k, 0.0f};
        renderer.DrawShape(MeshShape::CUBE, crown, {0.7f, 0.14f, 0.7f}, color, 0.8f, player.renderYaw);
        for (int n = 0; n < 5; ++n)
        {
            const Float angle = player.renderYaw + static_cast<Float>(n) * 1.257f;
            renderer.DrawShape(MeshShape::CUBE, crown + FVec3{std::sin(angle) * 0.3f, 0.15f, std::cos(angle) * 0.3f},
                               {0.1f, 0.22f, 0.1f}, color, 1.0f, angle + 0.785f);
        }
        renderer.DrawGlow(chest, 2.5f, color, 0.08f + 0.06f * pulse);
        break;
    }
    case PowerKind::RAMPAGE:
    {
        // Horns and a red haze.
        for (int side = -1; side <= 1; side += 2)
        {
            const FVec3 horn = base + FVec3{0.0f, 2.0f, 0.0f} + RightXZ(player.renderYaw) * (0.22f * static_cast<Float>(side));
            renderer.DrawShape(MeshShape::CUBE, horn, {0.08f, 0.35f, 0.08f}, {1.0f, 0.95f, 0.85f}, 0.3f, player.renderYaw, 0.0f,
                               0.5f * static_cast<Float>(side));
        }
        renderer.DrawGlow(chest, 1.8f, color, 0.2f + 0.15f * pulse);
        break;
    }
    case PowerKind::OVERKILL:
    {
        // Pink orbs circling, and a hot aura.
        for (int n = 0; n < 4; ++n)
        {
            const Float angle = realTime * 3.0f + static_cast<Float>(n) * 1.571f;
            const FVec3 orb = chest + FVec3{std::sin(angle) * 0.8f, 0.3f * std::sin(angle * 2.0f), std::cos(angle) * 0.8f};
            renderer.DrawShape(MeshShape::SPHERE, orb, {0.16f, 0.16f, 0.16f}, color, 1.0f);
        }
        renderer.DrawGlow(chest, 1.8f, color, 0.18f + 0.12f * pulse);
        break;
    }
    case PowerKind::LASER:
    {
        // Glowing eyes and a faint sight line showing where the next beam will go.
        const FVec3 eye = World::PlayerEye(player);
        const FVec3 aim = math::GetDirectionFromYawPitch(player.renderYaw, player.pitch);
        const FVec3 right = RightXZ(player.renderYaw);
        const Bool flicker = std::sin(realTime * 31.0f) > 0.0f;
        for (int side = -1; side <= 1; side += 2)
        {
            const FVec3 socket = eye + right * (0.09f * static_cast<Float>(side)) + aim * 0.2f;
            renderer.DrawShape(MeshShape::SPHERE, socket, {0.1f, 0.1f, 0.1f}, color, 1.0f);
            renderer.DrawGlow(socket, flicker ? 0.35f : 0.25f, color, 0.6f);
        }
        renderer.DrawBeam(eye + aim * 0.3f, eye + aim * 14.0f, 0.012f, color, 1.0f);
        break;
    }
    case PowerKind::GLUTTON:
    {
        // A swirling mouth in the belly.
        renderer.DrawShape(MeshShape::SPHERE, chest + ForwardXZ(player.renderYaw) * 0.25f, {0.9f, 0.9f, 0.1f},
                           {0.02f, 0.0f, 0.04f}, 0.0f, player.renderYaw, 0.0f, realTime * 4.0f);
        renderer.DrawShape(MeshShape::SPHERE, chest + ForwardXZ(player.renderYaw) * 0.24f, {1.2f, 1.2f, 0.08f}, color, 1.0f,
                           player.renderYaw, 0.0f, -realTime * 3.0f);
        renderer.DrawGlow(chest, 2.4f, color, 0.15f + 0.1f * pulse);
        break;
    }
    case PowerKind::METEOR:
    {
        // Burning boots.
        for (int side = -1; side <= 1; side += 2)
        {
            const FVec3 foot = base + RightXZ(player.renderYaw) * (0.15f * static_cast<Float>(side)) + FVec3{0.0f, 0.1f, 0.0f};
            renderer.DrawShape(MeshShape::SPHERE, foot, {0.32f, 0.22f, 0.42f}, color, 1.0f, player.renderYaw);
            renderer.DrawGlow(foot, 0.6f + 0.2f * pulse, {1.0f, 0.6f, 0.2f}, 0.5f);
        }
        break;
    }
    default:
        break;
    }
}
} // namespace evo
