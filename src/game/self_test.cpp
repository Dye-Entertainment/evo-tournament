#include "game/self_test.h"
#include "game/characters.h"
#include "audio/sfx.h"
#include "game/bot.h"
#include "game/world.h"

#include "compiled/warning_off.h"
#include <cstdio>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
int ValidateWaypoints(const Arena &arena)
{
    int failures = 0;
    const FVec3 lift{0.0f, PLAYER_EYE_HEIGHT, 0.0f};
    for (int i = 0; i < static_cast<int>(arena.waypoints.size()); ++i)
    {
        const FVec3 a = arena.waypoints[i].position;
        if (arena.IsBlocked(PlayerBounds(a + FVec3{0.0f, 0.01f, 0.0f})))
        {
            std::printf("waypoint %d is inside geometry\n", i);
            ++failures;
        }
        for (const int link : arena.waypoints[i].links)
        {
            const FVec3 b = arena.waypoints[link].position;
            const auto &back_links = arena.waypoints[link].links;
            if (std::find(back_links.begin(), back_links.end(), i) == back_links.end())
            {
                continue;
            }
            if (!arena.HasLineOfSight(a + lift, b + lift))
            {
                std::printf("waypoint link %d -> %d has no line of sight\n", i, link);
                ++failures;
            }
        }
    }
    if (arena.pickupSpots.size() > 64)
    {
        std::printf("%zu pickups, the snapshot holds at most 64\n", arena.pickupSpots.size());
        ++failures;
    }
    for (const PickupSpot &spot : arena.pickupSpots)
    {
        // Must stand on a floor, not inside a wall, and a bot must be able to see it from a waypoint.
        const FVec3 p = spot.position;
        RayHit floor;
        const Bool supported = arena.RayCast(p + FVec3{0.0f, 0.5f, 0.0f}, {0.0f, -1.0f, 0.0f}, 0.8f, floor);
        const Bool blocked = arena.IsBlocked(PlayerBounds(p + FVec3{0.0f, 0.01f, 0.0f}));
        const int nearest = arena.FindNearestWaypoint(p + FVec3{0.0f, 0.1f, 0.0f}, true);
        const Bool reachable =
            nearest >= 0 && math::GetLength(arena.waypoints[nearest].position - p) < 18.0f;
        if (!supported || blocked || !reachable)
        {
            std::printf("pickup %s at %.1f %.1f %.1f:%s%s%s\n", PickupName(spot.kind), p.x, p.y, p.z,
                        supported ? "" : " floating", blocked ? " inside geometry" : "",
                        reachable ? "" : " far from waypoints");
            ++failures;
        }
    }
    // Hazards must stay clear of the bot routes, pickups and spawns.
    for (const Hazard &hazard : arena.hazards)
    {
        if (hazard.kind == HazardKind::MAW)
        {
            // The serpents roam; the simulation checks where they go.
            continue;
        }
        const FVec3 center = hazard.position;
        const Float half_x = (hazard.area.max.x - hazard.area.min.x) * 0.5f + 0.6f;
        const Float half_z = (hazard.area.max.z - hazard.area.min.z) * 0.5f + 0.6f;
        const auto inside = [&](const FVec3 &p)
        {
            return std::fabs(p.x - center.x) < half_x && std::fabs(p.z - center.z) < half_z &&
                   std::fabs(p.y - center.y) < 2.0f;
        };
        for (const Waypoint &waypoint : arena.waypoints)
        {
            for (const int link : waypoint.links)
            {
                const FVec3 b = arena.waypoints[link].position;
                for (int step = 0; step <= 20; ++step)
                {
                    const FVec3 p = math::GetLerp(waypoint.position, b, static_cast<Float>(step) / 20.0f);
                    if (inside(p))
                    {
                        std::printf("hazard at %.1f %.1f crosses the bot route %.1f %.1f -> %.1f %.1f\n", center.x,
                                    center.z, waypoint.position.x, waypoint.position.z, b.x, b.z);
                        ++failures;
                        break;
                    }
                }
            }
        }
        for (const PickupSpot &spot : arena.pickupSpots)
        {
            if (inside(spot.position))
            {
                std::printf("hazard at %.1f %.1f covers a pickup\n", center.x, center.z);
                ++failures;
            }
        }
        for (const SpawnPoint &spawn : arena.spawnPoints)
        {
            if (inside(spawn.position))
            {
                std::printf("hazard at %.1f %.1f covers a spawn\n", center.x, center.z);
                ++failures;
            }
        }
    }
    for (const SpawnPoint &spawn : arena.spawnPoints)
    {
        if (arena.IsBlocked(PlayerBounds(spawn.position + FVec3{0.0f, 0.01f, 0.0f})))
        {
            std::printf("spawn at %.1f %.1f %.1f is inside geometry\n", spawn.position.x,
                        spawn.position.y, spawn.position.z);
            ++failures;
        }
    }
    return failures;
}

// Stand on every launch pad and see where it throws you.
int ValidateLaunchPads(const Arena &arena)
{
    int failures = 0;
    for (const JumpPad &pad : arena.jumpPads)
    {
        if (!pad.aimed)
        {
            continue;
        }
        MoveState state;
        state.position = (pad.trigger.min + pad.trigger.max) * 0.5f;
        state.position.y = pad.trigger.min.y + 0.16f;
        state.onGround = true;
        MoveInput input;
        Bool launched = false;
        for (int frame = 0; frame < 60 * 5 && !(launched && state.onGround); ++frame)
        {
            MoveEvents events;
            StepMovement(state, input, 1.0f / 60.0f, arena, events);
            launched = launched || events.launched;
        }
        const FVec3 miss = state.position - pad.landing;
        if (!launched || std::fabs(miss.y) > 0.3f || LengthXZ(miss) > 2.5f)
        {
            std::printf("launch pad at %.1f %.1f %.1f lands at %.1f %.1f %.1f, aimed at %.1f %.1f %.1f\n",
                        (pad.trigger.min.x + pad.trigger.max.x) * 0.5f, pad.trigger.min.y, (pad.trigger.min.z + pad.trigger.max.z) * 0.5f, state.position.x, state.position.y,
                        state.position.z, pad.landing.x, pad.landing.y, pad.landing.z);
            ++failures;
        }
    }
    return failures;
}

// A floor with one long wall along +x: jump beside it, run along it, then kick off.
int ValidateWallRun()
{
    Arena arena;
    arena.boxes.push_back(ArenaBox{{FVec3{-50.0f, -1.0f, -50.0f}, FVec3{50.0f, 0.0f, 50.0f}}, FVec3{1.0f}});
    arena.boxes.push_back(ArenaBox{{FVec3{-50.0f, 0.0f, 2.0f}, FVec3{50.0f, 8.0f, 3.0f}}, FVec3{1.0f}});

    constexpr Float STEP = 1.0f / 60.0f;
    MoveState state;
    state.position = FVec3{-30.0f, 0.001f, 2.0f - PLAYER_HALF_WIDTH - 0.01f};
    state.onGround = true;
    MoveInput input;
    input.forward = 1.0f;
    input.yaw = 3.14159265f * 0.5f; // facing +x, wall on the left
    input.allowWallRun = true;

    int failures = 0;
    Bool started = false;
    Float run_seconds = 0.0f;
    Float peak_height = 0.0f;
    for (int frame = 0; frame < 240 && (!state.onGround || frame < 30); ++frame)
    {
        input.jump = frame == 25;
        MoveEvents events;
        StepMovement(state, input, STEP, arena, events);
        started = started || events.wallRunStarted;
        run_seconds += state.wallRunning ? STEP : 0.0f;
        peak_height = std::max(peak_height, state.position.y);
    }
    if (!started || run_seconds < 0.8f)
    {
        std::printf("wall run did not start or ended early (%.2fs)\n", run_seconds);
        ++failures;
    }
    if (run_seconds > 1.5f)
    {
        std::printf("wall run lasted too long (%.2fs)\n", run_seconds);
        ++failures;
    }
    std::printf("wall run %.2f s, peak height %.2f m\n", run_seconds, peak_height);
    if (peak_height < 2.0f)
    {
        std::printf("wall run peaked at only %.2f\n", peak_height);
        ++failures;
    }

    // Kick off: the jump has to push away from the wall and give the double jump back.
    state = MoveState{};
    state.position = FVec3{-30.0f, 0.001f, 2.0f - PLAYER_HALF_WIDTH - 0.01f};
    state.onGround = true;
    Bool kicked = false;
    for (int frame = 0; frame < 120 && !kicked; ++frame)
    {
        input.jump = frame == 25 || (state.wallRunning && state.wallRunTime > 0.3f);
        MoveEvents events;
        StepMovement(state, input, STEP, arena, events);
        if (events.wallJumped)
        {
            kicked = true;
            if (state.velocity.z > -5.0f || state.airJumps != 1 || state.velocity.y < 7.0f)
            {
                std::printf("wall jump had the wrong velocity (%.1f %.1f %.1f)\n", state.velocity.x,
                            state.velocity.y, state.velocity.z);
                ++failures;
            }
        }
    }
    if (!kicked)
    {
        std::printf("wall jump never happened\n");
        ++failures;
    }

    // Without permission (bots) nothing happens.
    state = MoveState{};
    state.position = FVec3{-30.0f, 0.001f, 2.0f - PLAYER_HALF_WIDTH - 0.01f};
    state.onGround = true;
    input.allowWallRun = false;
    for (int frame = 0; frame < 90; ++frame)
    {
        input.jump = frame == 25;
        MoveEvents events;
        StepMovement(state, input, STEP, arena, events);
        if (state.wallRunning)
        {
            std::printf("wall run started without being allowed\n");
            ++failures;
            break;
        }
    }
    return failures;
}
} // namespace

int ValidateSounds()
{
    Sfx sfx;
    if (!sfx.Initialize())
    {
        std::printf("audio device unavailable, sound check skipped\n");
        return 0;
    }
    if (!sfx.AllSoundsLoaded())
    {
        std::printf("some sounds failed to load\n");
        return 1;
    }
    sfx.SetMasterVolume(0.0f);
    for (int sound = 0; sound < static_cast<int>(Sound::COUNT); ++sound)
    {
        sfx.Play(static_cast<Sound>(sound));
        sfx.PlayAt(static_cast<Sound>(sound), FVec3{4.0f, 0.0f, 3.0f});
    }
    return 0;
}

namespace
{
// Runs each special weapon and the melee blade on two players and checks they do what they say.
int ValidateMechanics()
{
    int failures = 0;
    World world;
    MatchSettings settings;
    settings.botCount = 0;
    settings.arena = ArenaId::BASTION;
    world.Initialize(settings);
    const int a = world.AddPlayer("A", PlayerControl::LOCAL, -1);
    const int b = world.AddPlayer("B", PlayerControl::LOCAL, -1);
    constexpr Float STEP = 1.0f / 60.0f;
    const FVec3 spot{24.3f, 0.0f, 0.0f};
    const auto place = [&](const int id, const FVec3 &position)
    {
        Player &player = world.players[id];
        if (!player.alive)
        {
            world.HostRespawn(id);
        }
        player.move = MoveState{};
        player.move.position = position;
        player.move.onGround = true;
        player.health = 100;
        player.armor = 0;
        player.freezeTimer = 0.0f;
        player.shrinkTimer = 0.0f;
        player.floatTimer = 0.0f;
        player.slipTimer = 0.0f;
        player.slowTimer = 0.0f;
        player.meleeCooldown = 0.0f;
        player.chickenTimer = 0.0f;
        player.rocketTimer = 0.0f;
        player.power = PowerKind::NONE;
        player.powerTimer = 0.0f;
        player.laserTimer = 0.0f;
        player.fallPeak = 0.0f;
    };
    const auto reset = [&]()
    {
        place(a, spot);
        place(b, spot + FVec3{0.0f, 0.0f, 6.0f});
        world.projectiles.clear();
        world.monsters.clear();
        world.drops.clear();
        // The arena Maws stay away unless a check brings one out: one turning up at random on
        // the test spot would eat the players.
        for (size_t h = 0; h < world.arena.hazards.size() && h < world.hazardStates.size(); ++h)
        {
            if (world.arena.hazards[h].kind == HazardKind::MAW)
            {
                world.hazardStates[h].away = true;
                world.hazardStates[h].stayTimer = 1000.0f;
            }
        }
        // Earlier checks rack up frags: keep the match going.
        world.match.phase = MatchPhase::PLAYING;
        for (Player &player : world.players)
        {
            player.frags = 0;
        }
        static_cast<void>(world.TakeNewEvents());
    };
    const auto empower = [&](const PowerKind power)
    {
        world.players[a].power = power;
        world.players[a].powerTimer = PowerSeconds(power);
    };
    const auto tick = [&](const Float seconds)
    {
        for (int f = 0; f < static_cast<int>(seconds * 60.0f); ++f)
        {
            world.HostTick(STEP, MoveInput{}, FireRequest{});
        }
    };
    const auto fire = [&](const WeaponId weapon)
    {
        Player &shooter = world.players[a];
        shooter.weapon = weapon;
        shooter.hasWeapon[static_cast<int>(weapon)] = true;
        shooter.ammo[static_cast<int>(weapon)] = 5;
        const FVec3 eye = World::PlayerEye(shooter);
        const primitive::AxisAlignedBox box = World::HitBounds(world.players[b]);
        world.HostFire(a, eye, math::GetNormalized((box.min + box.max) * 0.5f - eye), 1);
    };
    const auto killed_by = [&](const DamageSource source)
    {
        for (const GameEvent &event : world.TakeNewEvents())
        {
            if (event.type == EventType::KILL && event.b == b &&
                static_cast<DamageSource>(event.c & 0x7F) == source)
            {
                return true;
            }
        }
        return false;
    };
    const auto check = [&](const Bool ok, const Char *what)
    {
        std::printf("  %-34s %s\n", what, ok ? "ok" : "FAILED");
        failures += ok ? 0 : 1;
    };
    std::printf("== weapon mechanics\n");

    reset();
    place(b, spot + FVec3{0.0f, 0.0f, 1.6f});
    world.HostMelee(a, World::PlayerEye(world.players[a]), {0.0f, -0.2f, 1.0f});
    check(world.players[b].alive && World::Finishing(world.players[b]), "melee at arm's length starts a finisher");
    tick(FinisherSeconds(FinisherId::SABER) + 0.1f);
    check(!world.players[b].alive && killed_by(DamageSource::MELEE), "and the finisher kills");
    reset();
    place(b, spot + FVec3{0.0f, 0.0f, 4.0f});
    world.HostMelee(a, World::PlayerEye(world.players[a]), {0.0f, 0.0f, 1.0f});
    check(world.players[b].alive, "melee misses out of reach");

    reset();
    fire(WeaponId::FREEZE);
    const Bool frozen = world.players[b].freezeTimer > 0.0f && world.players[b].alive;
    tick(0.2f);
    fire(WeaponId::RAIL);
    check(frozen && !world.players[b].alive && killed_by(DamageSource::SHATTER), "freeze then shatter");

    reset();
    fire(WeaponId::SHRINK);
    const Bool shrunk = world.players[b].shrinkTimer > 0.0f;
    world.players[a].move.position = world.players[b].move.position + FVec3{0.2f, 0.3f, 0.0f};
    tick(0.1f);
    check(shrunk && !world.players[b].alive && killed_by(DamageSource::SQUASH), "shrink then squash");

    reset();
    const FVec3 before_a = world.players[a].move.position;
    const FVec3 before_b = world.players[b].move.position;
    fire(WeaponId::SWAP);
    check(math::GetLength(world.players[a].move.position - before_b) < 0.1f &&
              math::GetLength(world.players[b].move.position - before_a) < 0.1f,
          "switcheroo swaps places");

    reset();
    Float peak = 0.0f;
    world.players[a].weapon = WeaponId::GRAV;
    {
        Projectile orb;
        orb.owner = static_cast<UInt8>(a);
        orb.kind = ProjectileKind::GRAV;
        orb.position = world.players[b].move.position + FVec3{0.0f, 1.0f, -1.2f};
        orb.velocity = {0.0f, 0.0f, 20.0f};
        orb.life = 2.0f;
        orb.id = 999;
        world.projectiles.push_back(orb);
    }
    for (int f = 0; f < 60 * 6; ++f)
    {
        world.HostTick(STEP, MoveInput{}, FireRequest{});
        peak = std::max(peak, world.players[b].move.position.y);
    }
    check(peak > 5.0f && (!world.players[b].alive || world.players[b].health < 60), "grav lifter floats and slams");
    std::printf("    rose %.1f m, health %d\n", peak, world.players[b].health);

    reset();
    {
        Projectile hole;
        hole.owner = static_cast<UInt8>(a);
        hole.kind = ProjectileKind::SINGULARITY;
        hole.position = world.players[b].move.position + FVec3{0.0f, 1.5f, 7.0f};
        hole.resting = true;
        hole.life = SINGULARITY_SECONDS;
        hole.id = 998;
        world.projectiles.push_back(hole);
    }
    const Float start_gap = 7.0f;
    tick(1.0f);
    const Float gap = math::GetLength(world.projectiles.empty() ? FVec3{} : world.projectiles[0].position -
                                                                       world.players[b].move.position);
    check(!world.players[b].alive || gap < start_gap - 2.0f, "singularity pulls players in");
    tick(3.0f);
    check(world.projectiles.empty(), "singularity collapses");

    reset();
    {
        // A chicken launched off to the side should curve round into its prey.
        Projectile chicken;
        chicken.owner = static_cast<UInt8>(a);
        chicken.kind = ProjectileKind::CHICKEN;
        chicken.position = World::PlayerEye(world.players[a]);
        chicken.velocity = math::GetNormalized(FVec3{0.5f, 0.0f, 1.0f}) * GetWeaponDef(WeaponId::CLUCKER).projectileSpeed;
        chicken.life = 5.0f;
        chicken.id = 997;
        world.projectiles.push_back(chicken);
    }
    world.players[b].move.position = world.players[b].move.position + FVec3{0.0f, 0.0f, 6.0f};
    tick(2.0f);
    check(world.players[b].health < 100 || !world.players[b].alive, "cluckbuster chickens home in");

    std::printf("== chaos\n");
    reset();
    fire(WeaponId::POLYMORPH);
    const Bool chicken = world.players[b].chickenTimer > 0.0f && world.players[b].alive;
    world.players[a].fireCooldown = 0.0f;
    fire(WeaponId::RIFLE);
    check(chicken && !world.players[b].alive && killed_by(DamageSource::POLYMORPH), "poultry ray: chickens die in one hit");

    reset();
    empower(PowerKind::TITAN);
    world.players[a].move.position = world.players[b].move.position + FVec3{0.5f, 0.0f, 0.0f};
    tick(0.1f);
    check(!world.players[b].alive && killed_by(DamageSource::STOMP), "titan stomps");

    reset();
    empower(PowerKind::GLUTTON);
    place(b, spot + FVec3{0.0f, 0.0f, 6.0f});
    tick(1.5f);
    check(!world.players[b].alive && killed_by(DamageSource::DEVOUR), "glutton pulls in and devours");

    reset();
    empower(PowerKind::RAMPAGE);
    place(b, spot + FVec3{0.0f, 0.0f, 1.8f});
    world.players[a].move.velocity = FVec3{0.0f, 0.0f, 12.0f};
    tick(0.4f);
    check(!world.players[b].alive && killed_by(DamageSource::RAMPAGE), "rampage runs people over");

    reset();
    empower(PowerKind::LASER);
    {
        const FVec3 eye = World::PlayerEye(world.players[a]);
        const primitive::AxisAlignedBox box = World::HitBounds(world.players[b]);
        math::GetYawPitchFromDirection((box.min + box.max) * 0.5f - eye, world.players[a].yaw, world.players[a].pitch);
    }
    tick(0.1f);
    check(!world.players[b].alive && killed_by(DamageSource::LASER), "laser eyes kill what you look at");
    reset();
    empower(PowerKind::LASER);
    world.players[a].yaw = math::PI;
    world.players[a].pitch = 0.0f;
    tick(1.5f);
    check(world.players[b].alive, "laser eyes miss when looking away");

    reset();
    empower(PowerKind::OVERKILL);
    fire(WeaponId::RIFLE);
    check(!world.players[b].alive, "overkill one-shots with the rifle");

    reset();
    empower(PowerKind::METEOR);
    place(b, spot + FVec3{0.0f, 0.0f, 3.0f});
    world.players[a].move.onGround = false;
    world.players[a].move.position = spot + FVec3{0.0f, 0.6f, 0.0f};
    world.players[a].move.velocity = FVec3{0.0f, -14.0f, 0.0f};
    tick(0.3f);
    check(!world.players[b].alive && killed_by(DamageSource::METEOR) && world.players[a].alive, "meteor boots crater on landing");

    reset();
    {
        Monster boomer;
        boomer.id = 200;
        boomer.kind = MonsterKind::BOOMER;
        boomer.phase = MonsterPhase::ACTIVE;
        boomer.phaseTime = 1.0f;
        boomer.health = 30;
        boomer.lifeLeft = 40.0f;
        boomer.move.position = world.players[b].move.position + FVec3{1.5f, 0.0f, 0.0f};
        boomer.move.onGround = true;
        world.monsters.push_back(boomer);
    }
    world.players[a].move.position = spot - FVec3{0.0f, 0.0f, 12.0f};
    tick(1.5f);
    check(!world.players[b].alive && killed_by(DamageSource::BOOMER), "boomer runs in and blows up");

    reset();
    {
        Monster gazer;
        gazer.id = 201;
        gazer.kind = MonsterKind::GAZER;
        gazer.phase = MonsterPhase::ACTIVE;
        gazer.phaseTime = 1.0f;
        gazer.health = 90;
        gazer.lifeLeft = 40.0f;
        gazer.move.position = spot + FVec3{3.0f, 3.0f, 3.0f};
        world.monsters.push_back(gazer);
    }
    world.players[a].health = 1000;
    for (int k = 0; k < 6; ++k)
    {
        world.players[a].fireCooldown = 0.0f;
        world.players[a].ammo[static_cast<int>(WeaponId::RAIL)] = 5;
        world.players[a].weapon = WeaponId::RAIL;
        world.players[a].hasWeapon[static_cast<int>(WeaponId::RAIL)] = true;
        const FVec3 eye = World::PlayerEye(world.players[a]);
        world.HostFire(a, eye, math::GetNormalized(world.monsters.empty() ? FVec3{0.0f, 1.0f, 0.0f}
                                                                        : world.monsters[0].move.position - eye),
                       1);
        tick(0.05f);
    }
    check(world.monsters.empty(), "rails pop a gazer");
    {
        Bool dropped = false;
        for (const Drop &drop : world.drops)
        {
            dropped |= drop.kind == PickupKind::WEAPON_GAZE;
        }
        check(dropped, "a dead gazer drops the gazer eye");
    }

    std::printf("== monster guns\n");
    const int c = world.AddPlayer("C", PlayerControl::LOCAL, -1);
    const auto aim_at = [&](const int target)
    {
        Player &shooter = world.players[a];
        const FVec3 eye = World::PlayerEye(shooter);
        const primitive::AxisAlignedBox box = World::HitBounds(world.players[target]);
        const FVec3 direction = math::GetNormalized((box.min + box.max) * 0.5f - eye);
        math::GetYawPitchFromDirection(direction, shooter.yaw, shooter.pitch);
        return direction;
    };
    const auto shoot_with = [&](const WeaponId weapon, const int target)
    {
        Player &shooter = world.players[a];
        shooter.weapon = weapon;
        shooter.hasWeapon[static_cast<int>(weapon)] = true;
        shooter.ammo[static_cast<int>(weapon)] = 5;
        shooter.fireCooldown = 0.0f;
        const FVec3 direction = aim_at(target);
        world.HostFire(a, World::PlayerEye(shooter), direction, 1);
    };

    reset();
    place(c, spot + FVec3{0.0f, 0.0f, 10.0f});
    shoot_with(WeaponId::GAZE, b);
    const Bool both_alive = world.players[b].alive && world.players[c].alive;
    tick(0.8f);
    check(both_alive && !world.players[b].alive && !world.players[c].alive, "gazer eye charges, then pierces a line");

    reset();
    place(c, spot + FVec3{30.0f, 0.0f, 0.0f});
    place(b, spot + FVec3{0.0f, 0.0f, 9.0f});
    shoot_with(WeaponId::BUDDY, b);
    Bool buddy_kill = false;
    for (int k = 0; k < 15 && !buddy_kill; ++k)
    {
        for (int f = 0; f < 12; ++f)
        {
            world.HostTick(STEP, MoveInput{}, FireRequest{});
            for (const GameEvent &e : world.TakeNewEvents())
            {
                buddy_kill |= e.type == EventType::KILL && e.b == b && static_cast<DamageSource>(e.c & 0x7F) == DamageSource::BUDDY;
            }
        }
    }
    check(buddy_kill, "boomer pack bomb walks over and blows up");

    reset();
    place(c, spot + FVec3{30.0f, 0.0f, 0.0f});
    place(b, spot + FVec3{0.0f, 0.0f, 9.0f});
    shoot_with(WeaponId::JELLY, b);
    Bool jelly_kill = false;
    for (int k = 0; k < 15 && !jelly_kill; ++k)
    {
        for (int f = 0; f < 12; ++f)
        {
            world.HostTick(STEP, MoveInput{}, FireRequest{});
            for (const GameEvent &e : world.TakeNewEvents())
            {
                jelly_kill |= e.type == EventType::KILL && e.b == b && static_cast<DamageSource>(e.c & 0x7F) == DamageSource::JELLY;
            }
        }
    }
    check(jelly_kill, "thumper cannon jelly crushes on landing");
    world.players[c].active = false;

    // The Anvil Caller locks onto someone aimed near and drifts after them while it falls.
    reset();
    {
        place(b, spot + FVec3{0.0f, 0.0f, 14.0f});
        Player &shooter = world.players[a];
        shooter.weapon = WeaponId::ANVIL;
        shooter.hasWeapon[static_cast<int>(WeaponId::ANVIL)] = true;
        shooter.ammo[static_cast<int>(WeaponId::ANVIL)] = 2;
        shooter.fireCooldown = 0.0f;
        const FVec3 eye = World::PlayerEye(shooter);
        const FVec3 near_miss = math::GetNormalized(world.players[b].move.position + FVec3{1.4f, 1.0f, 0.0f} - eye);
        world.HostFire(a, eye, near_miss, 1);
        Bool squashed = false;
        for (int f = 0; f < 90 && !squashed; ++f)
        {
            // Walking sideways at a steady pace.
            world.players[b].move.position.x += 4.5f * STEP;
            world.HostTick(STEP, MoveInput{}, FireRequest{});
            squashed = !world.players[b].alive;
        }
        check(squashed && killed_by(DamageSource::ANVIL), "the anvil locks on and drops on a walking target");
    }

    std::printf("== reloading\n");
    reset();
    {
        Bool ammo_packs = false;
        for (const Pickup &pickup : world.pickups)
        {
            ammo_packs |= IsAmmoPickup(pickup.kind);
        }
        check(!ammo_packs, "no ammo packs in the arena");
        Player &shooter = world.players[a];
        // Nothing should kill us while we wait (an earlier check leaves the Maw about).
        shooter.health = 30000;
        shooter.weapon = WeaponId::RAIL;
        shooter.hasWeapon[static_cast<int>(WeaponId::RAIL)] = true;
        shooter.ammo[static_cast<int>(WeaponId::RAIL)] = 1;
        world.ConsumeShot(shooter);
        tick(0.1f);
        const Bool reloading = shooter.reloadTimer > 0.0f && !world.CanFire(shooter);
        tick(WeaponReloadTime(WeaponId::RAIL) + 0.1f);
        check(reloading && shooter.ammo[static_cast<int>(WeaponId::RAIL)] == WeaponMagazine(WeaponId::RAIL),
              "an empty gun reloads by itself");
        shooter.ammo[static_cast<int>(WeaponId::RAIL)] = 1;
        const Bool started = World::StartReload(shooter);
        shooter.weapon = WeaponId::RIFLE;
        tick(0.1f);
        check(started && shooter.reloadTimer <= 0.0f && shooter.ammo[static_cast<int>(WeaponId::RAIL)] == 1,
              "R reloads, switching cancels it");
        check(WeaponReloadTime(WeaponId::GAZE) > WeaponReloadTime(WeaponId::RAIL) &&
                  WeaponReloadTime(WeaponId::RAIL) > WeaponReloadTime(WeaponId::RIFLE),
              "stronger guns reload slower");
    }

    reset();
    world.HostRespawn(a);
    int owned = 0;
    for (int w = 0; w < WEAPON_COUNT; ++w)
    {
        owned += world.players[a].hasWeapon[w] && world.players[a].ammo[w] > 0 ? 1 : 0;
    }
    check(owned == 3 && world.players[a].weapon != WeaponId::RIFLE, "respawn with two random guns");

    reset();
    for (size_t h = 0; h < world.arena.hazards.size(); ++h)
    {
        if (world.arena.hazards[h].kind != HazardKind::MAW)
        {
            continue;
        }
        HazardState &maw = world.hazardStates[h];
        maw.away = false;
        maw.phase = MonsterPhase::ACTIVE;
        maw.phaseTime = 10.0f;
        maw.stayTimer = 100.0f;
        maw.health = MAW_HEALTH;
        const primitive::AxisAlignedBox box = World::MawBounds(maw);
        const FVec3 center = (box.min + box.max) * 0.5f;
        const auto shoot = [&]()
        {
            Player &shooter = world.players[a];
            shooter.weapon = WeaponId::RAIL;
            shooter.hasWeapon[static_cast<int>(WeaponId::RAIL)] = true;
            shooter.ammo[static_cast<int>(WeaponId::RAIL)] = 5;
            world.HostFire(a, center + FVec3{0.0f, 2.5f, 0.0f}, {0.0f, -1.0f, 0.0f}, 1);
        };
        shoot();
        check(maw.health < MAW_HEALTH && maw.health > 0 && maw.rageTarget == a && maw.rageTimer > 0.0f,
              "shooting the maw enrages it");
        world.players[a].move.position = maw.position + FVec3{30.0f, 0.0f, 0.0f};
        tick(0.05f);
        check(maw.hunting == a, "the maw charges whoever shot it");
        // Its whole body can be hit, not just the head.
        maw.body.clear();
        World::UpdateMawBody(maw);
        {
            const Int16 before = maw.health;
            const FVec3 tail = maw.body[static_cast<size_t>(MAW_SEGMENTS - 3)] + FVec3{0.0f, 0.4f, 0.0f};
            Player &shooter = world.players[a];
            shooter.weapon = WeaponId::RAIL;
            shooter.hasWeapon[static_cast<int>(WeaponId::RAIL)] = true;
            shooter.ammo[static_cast<int>(WeaponId::RAIL)] = 5;
            shooter.fireCooldown = 0.0f;
            static_cast<void>(world.TakeNewEvents());
            world.HostFire(a, tail + FVec3{0.0f, 3.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 1);
            Bool marker = false;
            for (const GameEvent &event : world.TakeNewEvents())
            {
                marker |= event.type == EventType::HIT && event.a == a && event.b == 254;
            }
            check(maw.health < before && marker, "shooting the maw's tail hurts it and shows a hit marker");
        }
        maw.health = 5;
        shoot();
        check(maw.away && maw.health <= 0, "the maw can be killed");
        Bool power_left = false;
        for (const Drop &drop : world.drops)
        {
            power_left |= drop.kind == PickupKind::POWER_MAW;
        }
        check(power_left, "a slain maw leaves the maw power-up behind");
        break;
    }

    std::printf("== become the maw\n");
    reset();
    {
        const auto maws_out = [&]()
        {
            int out = 0;
            for (size_t h = 0; h < world.arena.hazards.size(); ++h)
            {
                out += world.arena.hazards[h].kind == HazardKind::MAW && !world.hazardStates[h].away ? 1 : 0;
            }
            return out;
        };
        for (size_t h = 0; h < world.arena.hazards.size(); ++h)
        {
            if (world.arena.hazards[h].kind == HazardKind::MAW)
            {
                HazardState &maw = world.hazardStates[h];
                maw.away = false;
                maw.phase = MonsterPhase::ACTIVE;
                maw.health = MAW_HEALTH;
            }
        }
        Player &snake = world.players[a];
        snake.health = 30000;
        const Bool got = world.TryGivePickup(snake, PickupKind::POWER_MAW);
        const Bool second = world.TryGivePickup(world.players[b], PickupKind::POWER_MAW);
        check(got && snake.power == PowerKind::MAW && !second, "only one player can be the maw");
        tick(4.0f);
        for (size_t h = 0; h < world.arena.hazards.size(); ++h)
        {
            world.hazardStates[h].stayTimer = 0.0f;
        }
        tick(1.0f);
        check(maws_out() == 0, "the arena's maw leaves while a player is the maw");
        check(!world.CanFire(snake), "the maw can't shoot");
        place(b, MawBiteCenter(snake.move.position, snake.yaw) + FVec3{0.0f, 0.0f, 0.0f});
        tick(0.3f);
        check(!world.players[b].alive && killed_by(DamageSource::MAW), "the player maw eats people");
        snake.powerTimer = 0.05f;
        for (int i = 0; i < 60 * 40; ++i)
        {
            world.HostTick(STEP, MoveInput{}, FireRequest{});
            if (maws_out() > 1)
            {
                break;
            }
        }
        check(maws_out() <= 1, "never more than one maw out");
    }

    std::printf("== maw sprint and death\n");
    reset();
    {
        Player &snake = world.players[a];
        empower(PowerKind::MAW);
        snake.stamina = 1.0f;
        snake.exhausted = false;
        MoveInput walk;
        walk.forward = 1.0f;
        const Float cruise = world.StatusMove(snake, walk).speedScale;
        snake.sprintHeld = true;
        const Float sprint = world.StatusMove(snake, walk).speedScale;
        check(sprint > cruise * 1.4f, "holding sprint makes the maw faster");
        for (int f = 0; f < 60 * 4; ++f)
        {
            World::StepStatusTimers(snake, STEP);
        }
        check(snake.exhausted && world.StatusMove(snake, walk).speedScale <= cruise + 0.001f,
              "sprinting runs the maw's stamina dry");
        snake.sprintHeld = false;
        for (int f = 0; f < 60 * 2; ++f)
        {
            World::StepStatusTimers(snake, STEP);
        }
        check(!snake.exhausted && snake.stamina > MAW_STAMINA_RESTART, "the maw's stamina comes back");
        world.drops.clear();
        world.Kill(a, b, DamageSource::RIFLE, false);
        Bool dropped = false;
        for (const Drop &drop : world.drops)
        {
            dropped |= drop.kind == PickupKind::POWER_MAW;
        }
        check(dropped && snake.power == PowerKind::NONE, "a player maw drops the power-up when killed");
    }

    std::printf("== banana peel mortar\n");
    reset();
    {
        // Lob one at the floor in front of us: it stays there.
        Player &shooter = world.players[a];
        shooter.weapon = WeaponId::PEEL;
        shooter.hasWeapon[static_cast<int>(WeaponId::PEEL)] = true;
        shooter.ammo[static_cast<int>(WeaponId::PEEL)] = 6;
        world.players[b].move.position = spot + FVec3{20.0f, 0.0f, 20.0f};
        world.HostFire(a, World::PlayerEye(shooter), math::GetNormalized(FVec3{0.0f, -0.6f, 1.0f}), 1);
        tick(1.5f);
        const Projectile *peel = nullptr;
        for (const Projectile &projectile : world.projectiles)
        {
            peel = projectile.kind == ProjectileKind::PEEL ? &projectile : peel;
        }
        check(peel != nullptr && peel->resting, "a peel lands and lies on the floor");
        if (peel != nullptr)
        {
            const FVec3 at = peel->position;
            place(b, at + FVec3{0.0f, 0.0f, -1.5f});
            world.players[b].move.velocity = FVec3{0.0f, 0.0f, 6.0f};
            static_cast<void>(world.TakeNewEvents());
            for (int f = 0; f < 20; ++f)
            {
                MoveInput walk;
                walk.forward = 1.0f;
                world.players[b].move.velocity.z = std::max(world.players[b].move.velocity.z, 6.0f);
                world.HostTick(STEP, MoveInput{}, FireRequest{});
            }
            const Player &victim = world.players[b];
            check(victim.slipTimer > 0.0f && victim.health < 100 && LengthXZ(victim.move.velocity) > 8.0f,
                  "stepping on it slips you, hurts, and sends you skidding");
            Bool consumed = true;
            for (const Projectile &projectile : world.projectiles)
            {
                consumed &= projectile.kind != ProjectileKind::PEEL;
            }
            check(consumed && !world.CanFire(victim), "the peel is used up; you can't shoot while you slip");
        }
        // A skidding player bowls over whoever they slide into.
        reset();
        Player &slider = world.players[b];
        slider.slipTimer = 0.0f;
        place(a, spot + FVec3{0.0f, 0.0f, 3.0f});
        world.players[a].slipTimer = 0.0f;
        world.Slip(b, a, FVec3{0.0f, 0.0f, -1.0f});
        place(a, slider.move.position + FVec3{0.0f, 0.0f, -2.5f});
        tick(0.4f);
        check(world.players[a].slipTimer > 0.0f, "skidding into someone knocks them over too");
    }

    std::printf("== finishers\n");
    for (int f = 0; f < FINISHER_COUNT; ++f)
    {
        const auto kind = static_cast<FinisherId>(f);
        reset();
        place(b, spot + FVec3{0.0f, 0.0f, 1.6f});
        world.players[a].finisher = static_cast<UInt8>(kind);
        world.HostMelee(a, World::PlayerEye(world.players[a]), {0.0f, -0.2f, 1.0f});
        Player &attacker = world.players[a];
        Player &victim = world.players[b];
        const Bool locked = World::Finishing(attacker) && World::Finishing(victim) && World::Helpless(attacker) &&
                            World::Helpless(victim) && !world.CanMelee(attacker) && !world.CanFire(attacker);
        tick(FinisherSeconds(kind) * 0.5f);
        // Halfway through, the attacker shrugs off a rail shot and an instant kill.
        world.Damage(a, b, 500, DamageSource::RAIL, false);
        world.Kill(a, b, DamageSource::MAW, false);
        const Bool untouched = attacker.alive && attacker.health == 100 && victim.alive &&
                               World::Finishing(attacker);
        tick(FinisherSeconds(kind) * 0.5f + 0.05f);
        const Bool freed = !World::Finishing(attacker) && !World::Helpless(attacker);
        Bool done = false;
        switch (kind)
        {
        case FinisherId::RECTIFIER:
            done = victim.alive && victim.rocketTimer > 0.0f;
            tick(ROCKET_SECONDS + 0.1f);
            done = done && !victim.alive && killed_by(DamageSource::RECTIFIER);
            break;
        case FinisherId::PUMP:
            done = !victim.alive && killed_by(DamageSource::PUMP);
            break;
        default:
            done = !victim.alive && killed_by(DamageSource::MELEE);
            break;
        }
        std::printf("  %s:\n", FinisherName(kind));
        check(locked, "  both locked into the animation");
        check(untouched, "  the attacker can't be hurt meanwhile");
        check(freed, "  the attacker is let go at the end");
        check(done && attacker.frags == 1, "  and the victim dies: a frag");
    }
    check(SeveredLimbs(FinisherSeconds(FinisherId::SABER)) == 0x0F && SeveredLimbs(0.1f) == 0,
          "the lightsaber takes all four limbs");
    check(PumpSwell(FinisherSeconds(FinisherId::PUMP)) >= 0.999f && PumpSwell(0.1f) == 0.0f,
          "the pump swells them all the way");
    // A victim whose attacker leaves mid-finisher is let go.
    reset();
    place(b, spot + FVec3{0.0f, 0.0f, 1.6f});
    world.HostMelee(a, World::PlayerEye(world.players[a]), {0.0f, -0.2f, 1.0f});
    world.EndFinisher(a);
    check(!World::Finishing(world.players[b]) && !World::Helpless(world.players[b]), "an ended finisher lets go");

    std::printf("== dubstep beam\n");
    reset();
    {
        // Two metres off to the side at fifteen metres still counts.
        place(b, spot + FVec3{2.0f, 0.0f, 15.0f});
        const FVec3 eye = World::PlayerEye(world.players[a]);
        check(world.DubstepTarget(a, eye, FVec3{0.0f, 0.0f, 1.0f}) == b, "the dubstep beam is wide and forgiving");
    }
    return failures;
}

int ValidateInfected()
{
    std::printf("== infected\n");
    int failures = 0;
    const auto check = [&failures](const Bool ok, const Char *what)
    {
        std::printf("  %-34s %s\n", what, ok ? "ok" : "FAILED");
        failures += ok ? 0 : 1;
    };
    constexpr Float STEP = 1.0f / 60.0f;
    World world;
    MatchSettings settings;
    settings.mode = GameMode::INFECTED;
    settings.arena = ArenaId::QUARANTINE;
    world.Initialize(settings);
    const int a = world.AddPlayer("A", PlayerControl::LOCAL, -1);
    const int b = world.AddPlayer("B", PlayerControl::LOCAL, -1);
    const int c = world.AddPlayer("C", PlayerControl::LOCAL, -1);
    const auto tick = [&](const Float seconds)
    {
        for (int f = 0; f < static_cast<int>(seconds * 60.0f); ++f)
        {
            world.HostTick(STEP, MoveInput{}, FireRequest{});
        }
    };
    world.monsters.clear();
    tick(1.0f);
    int infected = 0;
    for (const Player &player : world.players)
    {
        infected += player.active && player.infected ? 1 : 0;
    }
    check(infected == 0, "nobody turns at first");
    tick(OUTBREAK_DELAY + 0.5f);
    int zombie = -1;
    infected = 0;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (world.players[i].active && world.players[i].infected)
        {
            ++infected;
            zombie = i;
        }
    }
    check(infected == 1, "then one player is patient zero");
    if (zombie < 0)
    {
        return failures;
    }
    const int s1 = zombie == a ? b : a;
    const int s2 = zombie == c ? b : c;
    Player &z = world.players[zombie];
    z.fireCooldown = 0.0f;
    check(!z.hasWeapon[static_cast<int>(WeaponId::RIFLE)] && z.health == INFECTED_HEALTH && world.CanFire(z) &&
              !world.CanThrow(z, false) && !world.CanMelee(z),
          "a zombie has no guns, only vomit");
    check(!world.TryGivePickup(z, PickupKind::WEAPON_RAIL) && !world.TryGivePickup(z, PickupKind::POWER_TITAN),
          "zombies can't pick up guns or powers");
    const auto place = [&](const int id, const FVec3 &at)
    {
        Player &player = world.players[id];
        if (!player.alive)
        {
            world.HostRespawn(id);
        }
        player.move = MoveState{};
        player.move.position = at;
        player.move.onGround = true;
    };
    const FVec3 street{0.0f, 0.0f, 40.0f};
    place(zombie, street);
    place(s1, street + FVec3{0.0f, 0.0f, 12.0f});
    place(s2, street + FVec3{-30.0f, 0.0f, 0.0f});
    world.players[s1].health = 100;
    // Survivors can't hurt each other; they can hurt the zombie.
    world.Damage(s2, s1, 50, DamageSource::RIFLE, false);
    world.Damage(zombie, s1, 50, DamageSource::RIFLE, false);
    check(world.players[s2].health == 100 && z.health == INFECTED_HEALTH - 50, "no friendly fire between survivors");
    // Vomit at a survivor: they're slowed.
    z.fireCooldown = 0.0f;
    const FVec3 mouth = World::PlayerEye(z);
    world.HostFire(zombie, mouth, math::GetNormalized(world.players[s1].move.position + FVec3{0.0f, 0.2f, 0.0f} - mouth), 1);
    tick(1.0f);
    check(world.players[s1].slowTimer > 0.0f && world.players[s1].health == 100, "vomit slows survivors, doesn't hurt");
    const MoveInput slowed = world.StatusMove(world.players[s1], MoveInput{});
    check(slowed.speedScale < 0.6f && world.StatusMove(z, MoveInput{}).speedScale > 1.1f,
          "zombies are fast, vomit makes you slow");
    // One touch turns them.
    place(s1, z.move.position + FVec3{0.8f, 0.0f, 0.0f});
    const Int16 frags = z.frags;
    tick(0.1f);
    check(world.players[s1].infected && world.players[s1].alive && z.frags == frags + 1,
          "a zombie's touch turns a survivor");
    // A zombie dies to bullets and comes back far from the survivors.
    world.Kill(s1, s2, DamageSource::RIFLE, false);
    world.players[s1].wantsRespawn = true;
    tick(ZOMBIE_RESPAWN + 1.0f);
    const Float away = math::GetLength(world.players[s1].move.position - world.players[s2].move.position);
    check(world.players[s1].alive && world.players[s1].infected && away > 50.0f,
          "zombies respawn far from survivors");
    // Last survivor turned: the zombies win the round.
    place(s2, z.move.position + FVec3{0.0f, 0.0f, 0.8f});
    tick(0.1f);
    check(world.match.phase == MatchPhase::ENDED && !world.match.survivorsWon, "everyone infected ends the round");
    tick(11.0f);
    int still = 0;
    for (const Player &player : world.players)
    {
        still += player.active && player.infected ? 1 : 0;
    }
    check(world.match.phase == MatchPhase::PLAYING && still == 0, "a new round starts clean");
    // Holding out to the end: the survivors win.
    tick(OUTBREAK_DELAY + 0.5f);
    world.match.timeRemaining = 0.05f;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (world.players[i].active && !world.players[i].infected)
        {
            place(i, FVec3{48.0f * (i == a ? 1.0f : -1.0f), 0.0f, 0.0f});
        }
    }
    tick(0.2f);
    check(world.match.phase == MatchPhase::ENDED && world.match.survivorsWon, "surviving the clock wins the round");

    // Bots playing it on Quarantine: the infection spreads.
    World sim;
    settings.botCount = 8;
    settings.botSkill = 0.6f;
    sim.Initialize(settings);
    for (int i = 0; i < settings.botCount; ++i)
    {
        sim.AddPlayer(BotName(i), PlayerControl::BOT, -1);
    }
    int conversions = 0;
    int vomits = 0;
    int rounds = 0;
    int survivor_wins = 0;
    Float round_time = 0.0f;
    int zombie_kills = 0;
    int survivor_deaths = 0;
    for (int f = 0; f < 60 * 600; ++f)
    {
        sim.HostTick(STEP, MoveInput{}, FireRequest{});
        for (const GameEvent &event : sim.TakeNewEvents())
        {
            conversions += event.type == EventType::INFECT && event.b != 255 ? 1 : 0;
            if (event.type == EventType::KILL && event.b < MAX_PLAYERS)
            {
                (sim.players[event.b].infected ? zombie_kills : survivor_deaths) += 1;
            }
            vomits += event.type == EventType::VOMIT ? 1 : 0;
            if (event.type == EventType::ROUND)
            {
                ++rounds;
                survivor_wins += event.a;
                round_time += INFECTED_ROUND_SECONDS - sim.match.timeRemaining;
            }
        }
    }
    std::printf("  10 minutes of bots: %d turned by touch, %d vomits, %d rounds (%d won by survivors, %.0f s each)\n",
                conversions, vomits, rounds, survivor_wins, rounds > 0 ? round_time / static_cast<Float>(rounds) : 0.0f);
    std::printf("  zombies killed %d, survivors died %d\n", zombie_kills, survivor_deaths);
    check(conversions >= 5 && vomits >= 10 && rounds >= 1, "bots spread the infection");
    return failures;
}

int SimulateArena(const ArenaId arena_id)
{
    World world;
    MatchSettings settings;
    settings.botCount = 8;
    settings.fragLimit = 1000;
    settings.timeLimitSeconds = 100000.0f;
    settings.botSkill = 0.6f;
    settings.arena = arena_id;
    world.Initialize(settings);
    std::printf("== %s: %zu boxes, %zu waypoints, %zu lights\n", world.arena.name.c_str(),
                world.arena.boxes.size(), world.arena.waypoints.size(), world.arena.lights.size());

    int failures = ValidateWaypoints(world.arena) + ValidateLaunchPads(world.arena);
    // Height that counts as "up on the high ground" for this level.
    const Float high_ground = arena_id == ArenaId::FOUNDRY ? 4.5f : 5.0f;
    for (int i = 0; i < settings.botCount; ++i)
    {
        world.AddPlayer(BotName(i), PlayerControl::BOT, -1);
    }

    constexpr Float STEP = 1.0f / 60.0f;
    constexpr int SECONDS = 300;
    int kills = 0;
    int pickups = 0;
    int explosions = 0;
    int shots = 0;
    int throws = 0;
    int mines = 0;
    int armed = 0;
    int max_projectiles = 0;
    int hazard_events = 0;
    std::array<Float, 16> maw_travel{};
    std::array<FVec3, 16> maw_last{};
    for (size_t h = 0; h < world.arena.hazards.size() && h < maw_last.size(); ++h)
    {
        maw_last[h] = world.arena.hazards[h].position;
    }
    std::array<int, static_cast<int>(DamageSource::COUNT)> kills_by{};
    std::array<int, WEAPON_COUNT> shots_by{};
    std::array<int, static_cast<int>(PickupKind::COUNT)> pickups_by{};
    int dances = 0;
    int drops_fell = 0;
    int drops_taken = 0;
    int powers = 0;
    int monster_arrivals = 0;
    int monster_leaves = 0;
    int monster_deaths = 0;
    int monster_attacks = 0;
    int maw_kills = 0;
    int ring_samples = 0;
    int sky_samples = 0;
    int altar_samples = 0;
    int samples = 0;
    std::array<FVec3, MAX_PLAYERS> last_positions{};
    std::array<int, MAX_PLAYERS> idle_seconds{};
    int max_idle = 0;
    for (int frame = 0; frame < SECONDS * 60; ++frame)
    {
        world.HostTick(STEP, MoveInput{}, FireRequest{});
        for (const GameEvent &event : world.TakeNewEvents())
        {
            kills += event.type == EventType::KILL ? 1 : 0;
            pickups += event.type == EventType::PICKUP ? 1 : 0;
            explosions += event.type == EventType::EXPLOSION ? 1 : 0;
            shots += event.type == EventType::SHOT ? 1 : 0;
            throws += event.type == EventType::THROW && event.b == 0 ? 1 : 0;
            mines += event.type == EventType::THROW && event.b == 1 ? 1 : 0;
            armed += event.type == EventType::MINE_ARMED ? 1 : 0;
            if (event.type == EventType::KILL)
            {
                ++kills_by[(event.c & 0x7F) % static_cast<int>(DamageSource::COUNT)];
            }
            hazard_events += event.type == EventType::HAZARD ? 1 : 0;
            dances += event.type == EventType::DANCE ? 1 : 0;
            if (event.type == EventType::SHOT)
            {
                const Bool beam = (event.c & 0x0F) == static_cast<int>(WeaponId::DUBSTEP);
                ++shots_by[beam ? static_cast<int>(WeaponId::DUBSTEP) : event.c % WEAPON_COUNT];
            }
            drops_fell += event.type == EventType::DROP && event.c == static_cast<UInt8>(DropAction::FALLING) ? 1 : 0;
            drops_taken += event.type == EventType::PICKUP && event.c == 255 ? 1 : 0;
            powers += event.type == EventType::POWER ? 1 : 0;
            if (event.type == EventType::MONSTER)
            {
                const auto action = static_cast<MonsterAction>(event.b);
                monster_arrivals += action == MonsterAction::ARRIVE_GATE || action == MonsterAction::ARRIVE_POOF ? 1 : 0;
                monster_leaves += action == MonsterAction::LEAVE_GATE || action == MonsterAction::LEAVE_POOF ? 1 : 0;
                monster_deaths += action == MonsterAction::DIE ? 1 : 0;
                maw_kills += action == MonsterAction::DIE && event.c == static_cast<UInt8>(MonsterKind::MAW) ? 1 : 0;
                monster_attacks += action == MonsterAction::ATTACK || action == MonsterAction::LAND ? 1 : 0;
            }
            if (event.type == EventType::PICKUP)
            {
                ++pickups_by[event.b % static_cast<int>(PickupKind::COUNT)];
            }
        }
        max_projectiles = std::max(max_projectiles, static_cast<int>(world.projectiles.size()));
        for (size_t h = 0; h < world.arena.hazards.size(); ++h)
        {
            if (world.arena.hazards[h].kind != HazardKind::MAW)
            {
                continue;
            }
            const FVec3 head = world.hazardStates[h].position;
            maw_travel[h % maw_travel.size()] += math::GetLength(head - maw_last[h % maw_last.size()]);
            maw_last[h % maw_last.size()] = head;
            if (frame % 30 == 0 && world.arena.IsBlocked(primitive::AxisAlignedBox{
                                       head + FVec3{-0.3f, 0.45f, -0.3f}, head + FVec3{0.3f, 1.3f, 0.3f}}))
            {
                std::printf("a maw is inside a wall at %.1f %.1f\n", head.x, head.z);
                ++failures;
            }
        }
        for (const Projectile &projectile : world.projectiles)
        {
            if (std::isnan(projectile.position.x) || std::isnan(projectile.position.y) ||
                std::isnan(projectile.position.z))
            {
                std::printf("NaN projectile position\n");
                ++failures;
                break;
            }
        }
        if (frame % 60 != 0)
        {
            continue;
        }
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            const Player &player = world.players[i];
            if (!player.active)
            {
                continue;
            }
            const FVec3 p = player.move.position;
            if (std::isnan(p.x) || std::isnan(p.y) || std::isnan(p.z))
            {
                std::printf("NaN position for %s\n", player.name.c_str());
                ++failures;
            }
            // Standing on a floor or pressed up against a ceiling (floating) is touching, not inside.
            primitive::AxisAlignedBox inside = PlayerBounds(p);
            inside.min.y += 0.01f;
            inside.max.y -= 0.01f;
            if (world.arena.IsBlocked(inside))
            {
                std::printf("%s embedded in geometry at %.2f %.2f %.2f\n", player.name.c_str(), p.x, p.y, p.z);
                ++failures;
            }
            if (!player.alive)
            {
                idle_seconds[i] = 0;
                last_positions[i] = p;
                continue;
            }
            ++samples;
            ring_samples += p.y > high_ground ? 1 : 0;
            sky_samples += p.y > 8.5f ? 1 : 0;
            altar_samples += (p.y > 2.0f && std::fabs(p.x) < 6 && std::fabs(p.z) < 6) ? 1 : 0;
            if (math::GetLength(p - last_positions[i]) < 0.5f)
            {
                ++idle_seconds[i];
                max_idle = std::max(max_idle, idle_seconds[i]);
                if (idle_seconds[i] == 8)
                {
                    const BotBrain &brain = player.brain;
                    const int node = brain.pathIndex < static_cast<int>(brain.path.size()) ? brain.path[brain.pathIndex] : -1;
                    std::printf("%s idle at %.1f %.1f %.1f goal %.1f %.1f %.1f node %d target %d;", player.name.c_str(), p.x,
                                p.y, p.z, brain.goalPosition.x, brain.goalPosition.y, brain.goalPosition.z, node,
                                brain.target);
                    for (size_t h = 0; h < world.hazardStates.size(); ++h)
                    {
                        if (world.arena.hazards[h].kind == HazardKind::MAW)
                        {
                            const HazardState &m = world.hazardStates[h];
                            std::printf(" maw %.1f %.1f hunting %d mood %d", m.position.x, m.position.z, m.hunting,
                                        static_cast<int>(m.maw));
                        }
                    }
                    std::printf("\n");
                }
            }
            else
            {
                idle_seconds[i] = 0;
            }
            last_positions[i] = p;
        }
    }

    std::printf("simulated %d s with %d bots\n", SECONDS, settings.botCount);
    std::printf("shots %d explosions %d kills %d pickups %d\n", shots, explosions, kills, pickups);
    std::printf("grenades %d mines %d armed %d most projectiles %d hazard events %d\n", throws, mines, armed,
                max_projectiles, hazard_events);
    for (size_t h = 0; h < world.arena.hazards.size() && h < maw_travel.size(); ++h)
    {
        if (world.arena.hazards[h].kind == HazardKind::MAW)
        {
            std::printf("maw %zu slithered %.0f m\n", h, maw_travel[h]);
            if (maw_travel[h] < 100.0f)
            {
                std::printf("a maw barely moved\n");
                ++failures;
            }
        }
    }
    const int hazard_kills = kills_by[static_cast<int>(DamageSource::LAVA)] +
                             kills_by[static_cast<int>(DamageSource::SPIKES)] +
                             kills_by[static_cast<int>(DamageSource::MAW)];
    // Hazards are meant to be deadly, but they shouldn't take over the match.
    if (hazard_kills * 3 > kills)
    {
        std::printf("hazards cause too many of the deaths (%d of %d)\n", hazard_kills, kills);
        ++failures;
    }
    std::printf("shots by");
    for (int weapon = 0; weapon < WEAPON_COUNT; ++weapon)
    {
        std::printf(" %s %d", DamageSourceName(SourceOf(static_cast<WeaponId>(weapon))), shots_by[weapon]);
    }
    std::printf("\nweapon pickups dubstep %d cricket %d, dances %d\n",
                pickups_by[static_cast<int>(PickupKind::WEAPON_DUBSTEP)],
                pickups_by[static_cast<int>(PickupKind::WEAPON_CRICKET)], dances);
    std::printf("chaos: drops %d taken %d powers %d, monsters in %d out %d died %d attacks %d, maws slain %d\n",
                drops_fell, drops_taken, powers, monster_arrivals, monster_leaves, monster_deaths, monster_attacks, maw_kills);
    std::printf("kills by");
    for (int source = 0; source < static_cast<int>(DamageSource::COUNT); ++source)
    {
        std::printf(" %s %d", DamageSourceName(static_cast<DamageSource>(source)), kills_by[source]);
    }
    std::printf("\n");
    if (throws == 0 || mines == 0 || armed == 0)
    {
        std::printf("bots never used grenades or mines\n");
        ++failures;
    }
    std::printf("time high %.1f%% up top %.1f%% in the middle %.1f%% longest idle %d s\n",
                100.0f * static_cast<Float>(ring_samples) / static_cast<Float>(std::max(samples, 1)),
                100.0f * static_cast<Float>(sky_samples) / static_cast<Float>(std::max(samples, 1)),
                100.0f * static_cast<Float>(altar_samples) / static_cast<Float>(std::max(samples, 1)),
                max_idle);
    for (const Player &player : world.players)
    {
        if (player.active)
        {
            std::printf("  %-8s frags %3d deaths %3d\n", player.name.c_str(), player.frags, player.deaths);
        }
    }
    if (kills < 20)
    {
        std::printf("too few kills\n");
        ++failures;
    }
    if (pickups < 20)
    {
        std::printf("too few pickups\n");
        ++failures;
    }
    if (ring_samples == 0)
    {
        std::printf("bots never reached the high ground\n");
        ++failures;
    }
    if (max_idle > 8)
    {
        std::printf("a bot stayed in place for %d seconds\n", max_idle);
        ++failures;
    }
    return failures;
}
} // namespace

// The console's bot switches: one model for every bot, and pausing them in place.
int ValidateBotSwitches()
{
    std::printf("== bot switches\n");
    int failures = 0;
    const auto check = [&failures](const Bool ok, const char *what)
    {
        std::printf("  %-34s %s\n", what, ok ? "ok" : "FAILED");
        failures += ok ? 0 : 1;
    };
    World world;
    MatchSettings settings;
    settings.botCount = 4;
    settings.botSkill = 0.8f;
    world.Initialize(settings);
    world.botCharacter = static_cast<Int8>(CharacterId::GILLIAN);
    for (int i = 0; i < settings.botCount; ++i)
    {
        world.AddPlayer(BotName(i), PlayerControl::BOT, -1);
    }
    Bool all_gillian = true;
    for (const Player &player : world.players)
    {
        all_gillian = all_gillian && (!player.active || player.character == static_cast<UInt8>(CharacterId::GILLIAN));
    }
    check(all_gillian, "new bots take the forced model");

    constexpr Float STEP = 1.0f / 60.0f;
    for (int frame = 0; frame < 120; ++frame)
    {
        world.HostTick(STEP, MoveInput{}, FireRequest{});
    }
    world.botsPaused = true;
    // Let them come to a stop and land, then watch.
    for (int frame = 0; frame < 120; ++frame)
    {
        world.HostTick(STEP, MoveInput{}, FireRequest{});
    }
    static_cast<void>(world.TakeNewEvents());
    std::array<FVec3, MAX_PLAYERS> before{};
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        before[static_cast<size_t>(i)] = world.players[i].move.position;
    }
    int shots = 0;
    for (int frame = 0; frame < 300; ++frame)
    {
        world.HostTick(STEP, MoveInput{}, FireRequest{});
        for (const GameEvent &event : world.TakeNewEvents())
        {
            shots += event.type == EventType::SHOT || event.type == EventType::MELEE ? 1 : 0;
        }
    }
    Float moved = 0.0f;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        if (player.active && player.alive)
        {
            const FVec3 delta = player.move.position - before[static_cast<size_t>(i)];
            moved = std::max(moved, std::sqrt(delta.x * delta.x + delta.z * delta.z));
        }
    }
    std::printf("  paused bots moved %.2f m, fired %d time(s)\n", moved, shots);
    check(moved < 0.3f && shots == 0, "paused bots stand still and hold fire");
    world.botsPaused = false;
    Float unpaused = 0.0f;
    for (int frame = 0; frame < 300; ++frame)
    {
        world.HostTick(STEP, MoveInput{}, FireRequest{});
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const FVec3 delta = world.players[i].move.position - before[static_cast<size_t>(i)];
        unpaused = std::max(unpaused, std::sqrt(delta.x * delta.x + delta.z * delta.z));
    }
    check(unpaused > 1.0f, "unpaused bots get going again");

    // A player finishes a paused Gillian bot, through the same tick the game runs.
    for (int f = 0; f < FINISHER_COUNT; ++f)
    {
        World duel;
        MatchSettings duel_settings;
        duel_settings.botCount = 1;
        duel.Initialize(duel_settings);
        duel.botCharacter = static_cast<Int8>(CharacterId::GILLIAN);
        duel.botsPaused = true;
        const int me = duel.AddPlayer("Me", PlayerControl::LOCAL, -1);
        const int bot = duel.AddPlayer("Bot", PlayerControl::BOT, -1);
        duel.players[me].finisher = static_cast<UInt8>(f);
        for (int frame = 0; frame < 60; ++frame)
        {
            duel.HostTick(STEP, MoveInput{}, FireRequest{});
        }
        Player &mine = duel.players[me];
        Player &target = duel.players[bot];
        // Stand right behind them, looking at them.
        const FVec3 spot = target.move.position - FVec3{0.0f, 0.0f, 1.3f};
        mine.move.position = spot;
        mine.move.velocity = {};
        mine.yaw = 0.0f;
        mine.pitch = -0.1f;
        FireRequest swing;
        swing.melee = true;
        swing.origin = World::PlayerEye(mine);
        swing.direction = math::GetDirectionFromYawPitch(mine.yaw, mine.pitch);
        swing.throwDirection = swing.direction;
        duel.HostTick(STEP, MoveInput{}, swing);
        const Bool started = World::Finishing(mine) && World::Finishing(target);
        for (int frame = 0; frame < 60 * 5; ++frame)
        {
            duel.HostTick(STEP, MoveInput{}, FireRequest{});
        }
        std::printf("  %s on a paused Gillian bot: started %d, frags %d\n", FinisherName(static_cast<FinisherId>(f)),
                    started ? 1 : 0, mine.frags);
        check(started && mine.frags == 1, "  the finisher lands and kills");
    }
    return failures;
}

int RunSelfTest()
{
    int failures = ValidateSounds();
    failures += ValidateWallRun();
    failures += ValidateMechanics();
    failures += ValidateInfected();
    failures += ValidateBotSwitches();
    for (int arena = 0; arena < ARENA_COUNT; ++arena)
    {
        const int arena_failures = SimulateArena(static_cast<ArenaId>(arena));
        std::printf("%s: %s\n", ArenaName(static_cast<ArenaId>(arena)), arena_failures == 0 ? "ok" : "FAILED");
        failures += arena_failures;
    }
    std::printf(failures == 0 ? "SELFTEST PASS\n" : "SELFTEST FAIL (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
} // namespace evo

#ifndef __EMSCRIPTEN__
#include "net/session.h"

namespace evo
{
int RunNetTest()
{
    World host_world;
    World client_world;
    net::Session host;
    net::Session client;
    MatchSettings settings;
    settings.botCount = 3;
    int failures = 0;

    if (!host.StartHost(host_world, settings, "Host", "27991"))
    {
        std::printf("host failed: %s\n", host.failureReason.c_str());
        return 1;
    }
    if (!client.StartClient(client_world, "Client", "127.0.0.1:27991"))
    {
        std::printf("client failed: %s\n", client.failureReason.c_str());
        return 1;
    }

    constexpr Float STEP = 1.0f / 60.0f;
    int client_events = 0;
    int remote_shots = 0;
    int remote_throws = 0;
    int fired = 0;
    FVec3 start_position;
    for (int frame = 0; frame < 60 * 6; ++frame)
    {
        host_world.HostTick(STEP, MoveInput{}, FireRequest{});
        host.Update(host_world, STEP);
        for (const GameEvent &event : host_world.TakeNewEvents())
        {
            if (event.type == EventType::SHOT && client.localPlayer >= 0 && event.a == client.localPlayer)
            {
                ++remote_shots;
            }
            if (event.type == EventType::THROW && client.localPlayer >= 0 && event.a == client.localPlayer)
            {
                ++remote_throws;
            }
        }
        client.Update(client_world, STEP);
        client_events += static_cast<int>(client_world.TakeNewEvents().size());

        if (client.state == net::SessionState::ACTIVE && client.localPlayer >= 0)
        {
            Player &me = client_world.players[client.localPlayer];
            if (frame == 120)
            {
                start_position = me.move.position;
            }
            if (frame > 120 && frame < 240 && me.alive)
            {
                MoveInput input;
                input.forward = 1.0f;
                input.yaw = me.yaw;
                MoveEvents events;
                StepMovement(me.move, input, STEP, client_world.arena, events);
            }
            if (frame % 30 == 0 && frame > 60 && me.alive)
            {
                client.SendFire(
                    WeaponId::RIFLE, EyePosition(me.move),
                    math::GetDirectionFromYawPitch(me.yaw, 0.0f), 0
                );
                ++fired;
            }
            if (frame == 200 && me.alive)
            {
                client.SendThrow(false, EyePosition(me.move), math::GetDirectionFromYawPitch(me.yaw, 0.3f));
            }
        }
    }

    const int remote_id = client.localPlayer;
    std::printf("client state %d local id %d events %d fired %d host saw shots %d\n",
                static_cast<int>(client.state), remote_id, client_events, fired, remote_shots);
    if (client.state != net::SessionState::ACTIVE || remote_id < 0)
    {
        std::printf("client never became active: %s\n", client.failureReason.c_str());
        return 1;
    }
    int client_active = 0;
    for (const Player &player : client_world.players)
    {
        client_active += player.active ? 1 : 0;
    }
    std::printf("client sees %d players, host has %d remote\n", client_active,
                host_world.CountPlayers(PlayerControl::REMOTE));
    if (client_active != 5 || host_world.CountPlayers(PlayerControl::REMOTE) != 1)
    {
        ++failures;
    }
    const FVec3 client_position = client_world.players[remote_id].move.position;
    const FVec3 host_position = host_world.players[remote_id].move.position;
    const Float moved = math::GetLength(client_position - start_position);
    const Float drift = math::GetLength(client_position - host_position);
    std::printf("client moved %.2f m, host/client drift %.2f m\n", moved, drift);
    if (client_world.players[remote_id].alive && (moved < 1.0f || drift > 1.0f))
    {
        ++failures;
    }
    std::printf("host saw %d grenade(s) from the client, client has %d left\n", remote_throws,
                client_world.players[remote_id].grenades);
    if (client_events == 0 || remote_shots == 0 || remote_throws != 1 ||
        client_world.players[remote_id].grenades != host_world.players[remote_id].grenades)
    {
        ++failures;
    }
    if (client_world.players[remote_id].name != "Client" || client_world.players[0].name != "Host")
    {
        std::printf("roster names wrong\n");
        ++failures;
    }

    // A melee swing from the client reaches the host, and a host-side warp (Switcheroo) moves the
    // client, whose state from before the warp is then ignored.
    int remote_melees = 0;
    const FVec3 warp_target = host_world.players[remote_id].move.position + FVec3{3.0f, 0.0f, 0.0f};
    for (int frame = 0; frame < 60; ++frame)
    {
        if (frame == 5 && client_world.players[remote_id].alive)
        {
            const Player &me = client_world.players[remote_id];
            client.SendMelee(World::PlayerEye(me), math::GetDirectionFromYawPitch(me.yaw, 0.0f));
        }
        if (frame == 20 && host_world.players[remote_id].alive)
        {
            Player &remote = host_world.players[remote_id];
            remote.move.position = warp_target;
            remote.warpCount = static_cast<UInt8>(remote.warpCount + 1);
        }
        host_world.HostTick(STEP, MoveInput{}, FireRequest{});
        host.Update(host_world, STEP);
        for (const GameEvent &event : host_world.TakeNewEvents())
        {
            remote_melees += event.type == EventType::MELEE && event.a == remote_id ? 1 : 0;
        }
        client.Update(client_world, STEP);
        static_cast<void>(client_world.TakeNewEvents());
    }
    const Float warp_error = math::GetLength(client_world.players[remote_id].move.position - warp_target);
    std::printf("host saw %d melee swing(s), client landed %.2f m from its warp\n", remote_melees, warp_error);
    if (client_world.players[remote_id].alive && (remote_melees != 1 || warp_error > 1.0f))
    {
        ++failures;
    }

    client.Shutdown(client_world);
    for (int frame = 0; frame < 30; ++frame)
    {
        host_world.HostTick(STEP, MoveInput{}, FireRequest{});
        host.Update(host_world, STEP);
    }
    std::printf("after disconnect host has %d remote players\n", host_world.CountPlayers(PlayerControl::REMOTE));
    if (host_world.CountPlayers(PlayerControl::REMOTE) != 0)
    {
        ++failures;
    }
    host.Shutdown(host_world);
    std::printf(failures == 0 ? "NETTEST PASS\n" : "NETTEST FAIL (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
} // namespace evo
#endif

