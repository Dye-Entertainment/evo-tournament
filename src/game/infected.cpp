// Game modes, and the rules of Infected: patient zero, converting survivors by touch, and the
// round ending when everyone has turned or the survivors hold out.
#include "game/world.h"

namespace evo
{
const Char *GameModeName(const GameMode mode)
{
    switch (mode)
    {
    case GameMode::INFECTED:
        return "Infected";
    default:
        return "Free for All";
    }
}

const Char *GameModeDescription(const GameMode mode)
{
    switch (mode)
    {
    case GameMode::INFECTED:
        return "One player turns into a fast zombie. Zombies have no guns: they vomit to slow you, and one "
               "touch turns you. Survive five minutes. Best on Quarantine.";
    default:
        return "Everyone for themselves. First to the frag limit wins.";
    }
}

Bool World::SameTeam(const int a, const int b) const
{
    if (!InfectedMode() || a < 0 || b < 0 || a >= MAX_PLAYERS || b >= MAX_PLAYERS)
    {
        return false;
    }
    return players[a].infected == players[b].infected;
}

void World::Infect(const int victim, const int by)
{
    Player &player = players[victim];
    if (!player.active || player.infected || (by >= 0 && Untouchable(player)))
    {
        return;
    }
    player.infected = true;
    // Turned where they stand: guns, grenades and power-ups gone, a zombie's health.
    player.hasWeapon = {};
    player.ammo = {};
    player.grenades = 0;
    player.mines = 0;
    player.reloadTimer = 0.0f;
    player.chargeTimer = 0.0f;
    player.power = PowerKind::NONE;
    player.powerTimer = 0.0f;
    player.lockTarget = -1;
    player.slowTimer = 0.0f;
    player.fireCooldown = 1.0f;
    if (player.alive)
    {
        player.health = INFECTED_HEALTH;
        player.armor = 0;
    }
    if (by >= 0 && by < MAX_PLAYERS && by != victim)
    {
        players[by].frags = static_cast<Int16>(players[by].frags + 1);
    }
    GameEvent event;
    event.type = EventType::INFECT;
    event.a = static_cast<UInt8>(victim);
    event.b = by >= 0 ? static_cast<UInt8>(by) : 255;
    event.p0 = player.move.position;
    EmitEvent(event);
}

void World::StepInfected(const Float delta_seconds)
{
    int active = 0;
    int zombies = 0;
    int survivors = 0;
    for (const Player &player : players)
    {
        if (!player.active)
        {
            continue;
        }
        ++active;
        if (player.infected)
        {
            ++zombies;
        }
        else
        {
            ++survivors;
        }
    }
    if (active < 2)
    {
        return;
    }

    // The outbreak: after a short calm, one random survivor turns.
    if (zombies == 0)
    {
        if (match.outbreakTimer > 0.0f)
        {
            match.outbreakTimer -= delta_seconds;
            if (match.outbreakTimer > 0.0f)
            {
                return;
            }
        }
        std::vector<int> candidates;
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            if (players[i].active && players[i].alive)
            {
                candidates.push_back(i);
            }
        }
        if (!candidates.empty())
        {
            match.outbreakTimer = 0.0f;
            Infect(candidates[static_cast<size_t>(random.NextInt(0, static_cast<int>(candidates.size()) - 1))], -1);
        }
        return;
    }
    if (survivors == 0)
    {
        EndInfectedRound(false);
        return;
    }

    // One touch from a zombie turns a survivor.
    for (int z = 0; z < MAX_PLAYERS; ++z)
    {
        const Player &zombie = players[z];
        if (!zombie.active || !zombie.alive || !zombie.infected || Helpless(zombie))
        {
            continue;
        }
        for (int s = 0; s < MAX_PLAYERS; ++s)
        {
            const Player &survivor = players[s];
            if (!survivor.active || !survivor.alive || survivor.infected)
            {
                continue;
            }
            const FVec3 offset = survivor.move.position - zombie.move.position;
            if (LengthXZ(offset) < INFECT_REACH && std::fabs(offset.y) < 1.8f)
            {
                Infect(s, z);
            }
        }
    }
}

void World::EndInfectedRound(const Bool survivors_won)
{
    match.phase = MatchPhase::ENDED;
    match.endTimer = 10.0f;
    match.survivorsWon = survivors_won;
    // The MVP: the best survivor if they held out, otherwise the zombie who turned the most.
    int best = -1;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = players[i];
        if (!player.active || player.infected == survivors_won)
        {
            continue;
        }
        if (best < 0 || player.frags > players[best].frags)
        {
            best = i;
        }
    }
    match.winner = best;
    GameEvent round;
    round.type = EventType::ROUND;
    round.a = survivors_won ? 1 : 0;
    EmitEvent(round);
    GameEvent end;
    end.type = EventType::MATCH_END;
    end.a = best >= 0 ? static_cast<UInt8>(best) : 255;
    EmitEvent(end);
}
} // namespace evo
