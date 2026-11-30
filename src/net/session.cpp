#include "net/session.h"
#include "game/bot.h"
#include "game/characters.h"

namespace evo::net
{
namespace
{
constexpr Float SNAPSHOT_INTERVAL = 0.05f;
constexpr Float ROSTER_INTERVAL = 1.0f;
constexpr Float HELLO_INTERVAL = 0.5f;
constexpr Float CLIENT_STATE_INTERVAL = 1.0f / 30.0f;
constexpr Float CONNECT_TIMEOUT = 20.0f;
constexpr Float SILENCE_TIMEOUT = 10.0f;
constexpr Float REMOTE_TIMEOUT = 12.0f;
constexpr size_t MAX_SNAPSHOT_EVENTS = 48;
constexpr UInt8 NO_PLAYER = 255;

constexpr UInt8 FLAG_ALIVE = 1 << 0;
constexpr UInt8 FLAG_BOT = 1 << 1;
constexpr UInt8 FLAG_GROUND = 1 << 2;
constexpr UInt8 FLAG_FIRING = 1 << 3;
constexpr UInt8 FLAG_INFECTED = 1 << 4;
constexpr UInt8 FLAG_RELOADING = 1 << 5;

std::vector<UInt8> SingleByte(const MessageType type)
{
    return std::vector<UInt8>{static_cast<UInt8>(type)};
}

Bool IsSane(const FVec3 &v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::fabs(v.x) < 100.0f &&
           std::fabs(v.y) < 100.0f && std::fabs(v.z) < 100.0f;
}
} // namespace

const ::net::TransportSettings &GetTransportSettings()
{
    static const ::net::TransportSettings settings{"evo-tourney-v1", 27777, 10.0f};
    return settings;
}

std::string DefaultHostAddress()
{
    return ::net::GetDefaultHostAddress(GetTransportSettings());
}

void Session::StartOffline(World &world, const MatchSettings &settings, const std::string &name)
{
    Shutdown(world);
    mode = SessionMode::OFFLINE;
    state = SessionState::ACTIVE;
    playerName = name;
    world.Initialize(settings);
    localPlayer = world.AddPlayer(name, PlayerControl::LOCAL, -1);
    if (localPlayer >= 0)
    {
        world.players[localPlayer].character = playerCharacter;
        world.players[localPlayer].finisher = playerFinisher;
    }
    FillBots(world);
}

Bool Session::StartHost(
    World &world, const MatchSettings &settings, const std::string &name,
    const std::string &host_address
)
{
    Shutdown(world);
    transport = ::net::CreateTransport(GetTransportSettings());
    address = host_address;
    if (!transport->StartHost(host_address))
    {
        Fail(transport->GetStatus());
        return false;
    }
    mode = SessionMode::HOST;
    state = SessionState::ACTIVE;
    playerName = name;
    world.Initialize(settings);
    localPlayer = world.AddPlayer(name, PlayerControl::LOCAL, -1);
    if (localPlayer >= 0)
    {
        world.players[localPlayer].character = playerCharacter;
        world.players[localPlayer].finisher = playerFinisher;
    }
    FillBots(world);
    return true;
}

Bool Session::StartClient(World &world, const std::string &name, const std::string &host_address)
{
    Shutdown(world);
    transport = ::net::CreateTransport(GetTransportSettings());
    address = host_address;
    playerName = name;
    world.Initialize(MatchSettings{});
    mode = SessionMode::CLIENT;
    state = SessionState::CONNECTING;
    connectTimer = 0.0f;
    helloTimer = 0.0f;
    silenceTimer = 0.0f;
    transportConnected = false;
    hasEventSequence = false;
    if (!transport->StartClient(host_address))
    {
        Fail(transport->GetStatus());
        return false;
    }
    return true;
}

void Session::Shutdown(World &world)
{
    if (transport)
    {
        if (mode == SessionMode::CLIENT && transportConnected)
        {
            transport->Send(0, SingleByte(MessageType::BYE));
        }
        else if (mode == SessionMode::HOST)
        {
            SendToRemotes(world, SingleByte(MessageType::BYE));
        }
        transport->Shutdown();
        transport.reset();
    }
    mode = SessionMode::NONE;
    state = SessionState::IDLE;
    localPlayer = -1;
    knownNames = {};
    messages.clear();
}

void Session::Fail(const std::string &reason)
{
    state = SessionState::FAILED;
    failureReason = reason.empty() ? std::string("Connection failed") : reason;
}

std::string Session::TransportStatus() const
{
    return transport ? transport->GetStatus() : std::string();
}

int Session::RemotePlayerCount(const World &world) const
{
    return world.CountPlayers(PlayerControl::REMOTE);
}

std::vector<std::string> Session::TakeMessages()
{
    std::vector<std::string> result;
    result.swap(messages);
    return result;
}

void Session::Update(World &world, const Float delta_seconds)
{
    if (mode == SessionMode::HOST)
    {
        HostUpdate(world, delta_seconds);
    }
    else if (mode == SessionMode::CLIENT)
    {
        ClientUpdate(world, delta_seconds);
    }
}

void Session::SetBots(World &world, const int count, const Float skill)
{
    if (mode != SessionMode::OFFLINE && mode != SessionMode::HOST)
    {
        return;
    }
    world.settings.botCount = std::clamp(count, 0, MAX_PLAYERS - 1);
    world.settings.botSkill = math::Clamp(skill, 0.0f, 1.0f);
    for (Player &player : world.players)
    {
        if (player.active && player.control == PlayerControl::BOT)
        {
            player.brain.skill = world.settings.botSkill;
        }
    }
    FillBots(world);
}

void Session::FillBots(World &world)
{
    int bots = world.CountPlayers(PlayerControl::BOT);
    for (int i = MAX_PLAYERS - 1; i >= 0 && bots > world.settings.botCount; --i)
    {
        if (world.players[i].active && world.players[i].control == PlayerControl::BOT)
        {
            messages.push_back(world.players[i].name + " left the match");
            world.RemovePlayer(i);
            --bots;
            rosterDirty = true;
        }
    }
    while (bots < world.settings.botCount)
    {
        std::string name;
        for (int index = 0; index < 64; ++index)
        {
            const std::string candidate = BotName(index);
            Bool taken = false;
            for (const Player &player : world.players)
            {
                taken |= player.active && player.name == candidate;
            }
            if (!taken)
            {
                name = candidate;
                break;
            }
        }
        if (world.AddPlayer(name, PlayerControl::BOT, -1) < 0)
        {
            break;
        }
        ++bots;
        rosterDirty = true;
    }
}

void Session::SendToRemotes(const World &world, const std::vector<UInt8> &data)
{
    if (!transport)
    {
        return;
    }
    for (const Player &player : world.players)
    {
        if (player.active && player.control == PlayerControl::REMOTE)
        {
            transport->Send(player.peer, data);
        }
    }
}

void Session::HostRemovePeer(World &world, const int peer)
{
    const int player_id = world.FindPlayerByPeer(peer);
    if (player_id < 0)
    {
        return;
    }
    messages.push_back(world.players[player_id].name + " left the match");
    world.RemovePlayer(player_id);
    rosterDirty = true;
    FillBots(world);
}

void Session::HostUpdate(World &world, const Float delta_seconds)
{
    TransportEvent event;
    while (transport && transport->Poll(event))
    {
        if (event.type == TransportEventType::DISCONNECTED)
        {
            HostRemovePeer(world, event.peer);
        }
        else if (event.type == TransportEventType::DATA)
        {
            HostReceive(world, event.peer, event.data);
        }
    }

    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        if (player.active && player.control == PlayerControl::REMOTE &&
            world.time - player.lastHeard > REMOTE_TIMEOUT)
        {
            HostRemovePeer(world, player.peer);
        }
    }

    snapshotTimer += delta_seconds;
    if (snapshotTimer >= SNAPSHOT_INTERVAL)
    {
        snapshotTimer = 0.0f;
        if (world.CountPlayers(PlayerControl::REMOTE) > 0)
        {
            SendToRemotes(world, BuildSnapshot(world));
        }
    }
    rosterTimer += delta_seconds;
    if (rosterDirty || rosterTimer >= ROSTER_INTERVAL)
    {
        rosterTimer = 0.0f;
        rosterDirty = false;
        if (world.CountPlayers(PlayerControl::REMOTE) > 0)
        {
            SendToRemotes(world, BuildRoster(world));
        }
    }
}

void Session::HostReceive(World &world, const int peer, const std::vector<UInt8> &data)
{
    ByteReader reader(data.data(), data.size());
    const auto type = static_cast<MessageType>(reader.U8());
    const int player_id = world.FindPlayerByPeer(peer);
    if (player_id >= 0)
    {
        world.players[player_id].lastHeard = world.time;
    }

    switch (type)
    {
    case MessageType::HELLO:
    {
        const UInt8 version = reader.U8();
        std::string name = reader.String();
        const UInt8 character = reader.U8();
        const UInt8 finisher = reader.U8();
        if (reader.Failed() && version == PROTOCOL_VERSION)
        {
            return;
        }
        if (version != PROTOCOL_VERSION)
        {
            ByteWriter writer;
            writer.U8(static_cast<UInt8>(MessageType::REJECT));
            writer.String("Version mismatch: please refresh the page");
            transport->Send(peer, writer.data);
            return;
        }
        int id = player_id;
        if (id < 0)
        {
            Bool has_free_slot = false;
            for (const Player &player : world.players)
            {
                has_free_slot |= !player.active;
            }
            if (!has_free_slot)
            {
                for (int i = MAX_PLAYERS - 1; i >= 0; --i)
                {
                    if (world.players[i].active && world.players[i].control == PlayerControl::BOT)
                    {
                        world.RemovePlayer(i);
                        break;
                    }
                }
            }
            if (name.empty())
            {
                name = "Player";
            }
            id = world.AddPlayer(name, PlayerControl::REMOTE, peer);
            if (id < 0)
            {
                ByteWriter writer;
                writer.U8(static_cast<UInt8>(MessageType::REJECT));
                writer.String("The match is full");
                transport->Send(peer, writer.data);
                return;
            }
            messages.push_back(world.players[id].name + " joined the match");
            rosterDirty = true;
        }
        if (world.players[id].character != character && character < CHARACTER_COUNT)
        {
            world.players[id].character = character;
            rosterDirty = true;
        }
        if (world.players[id].finisher != finisher && finisher < FINISHER_COUNT)
        {
            world.players[id].finisher = finisher;
            rosterDirty = true;
        }
        ByteWriter writer;
        writer.U8(static_cast<UInt8>(MessageType::WELCOME));
        writer.U8(static_cast<UInt8>(id));
        writer.I16(world.settings.fragLimit);
        writer.F32(world.settings.timeLimitSeconds);
        writer.U8(static_cast<UInt8>(world.settings.arena));
        writer.U8(static_cast<UInt8>(world.settings.mode));
        transport->Send(peer, writer.data);
        transport->Send(peer, BuildRoster(world));
        transport->Send(peer, BuildSnapshot(world));
        return;
    }
    case MessageType::CLIENT_STATE:
    {
        if (player_id < 0)
        {
            return;
        }
        Player &player = world.players[player_id];
        const UInt8 spawn_count = reader.U8();
        const FVec3 position = reader.Vec3();
        const FVec3 velocity = reader.Vec3();
        const Float yaw = reader.Angle();
        const Float pitch = reader.Angle();
        const UInt8 weapon = reader.U8();
        const UInt8 on_ground = reader.U8();
        const UInt8 emote = reader.U8();
        const UInt8 warp_count = reader.U8();
        const UInt8 reloads = reader.U8();
        if (reader.Failed() || spawn_count != player.spawnCount || warp_count != player.warpCount || !player.alive ||
            !IsSane(position) || !IsSane(velocity))
        {
            return;
        }
        player.move.position = position;
        player.move.velocity = velocity;
        player.move.onGround = on_ground != 0;
        player.yaw = yaw;
        player.pitch = pitch;
        if (weapon < WEAPON_COUNT && player.hasWeapon[weapon])
        {
            player.weapon = static_cast<WeaponId>(weapon);
        }
        if (emote != static_cast<UInt8>(player.emote) && emote < EMOTE_COUNT)
        {
            world.HostEmote(player_id, static_cast<Emote>(emote));
        }
        if (reloads != player.reloadsSeen)
        {
            player.reloadsSeen = reloads;
            World::StartReload(player);
        }
        return;
    }
    case MessageType::CLIENT_FIRE:
    {
        if (player_id < 0)
        {
            return;
        }
        Player &player = world.players[player_id];
        const UInt8 weapon = reader.U8();
        FVec3 origin = reader.Vec3();
        const FVec3 direction = math::GetNormalized(reader.Vec3());
        const UInt8 pellet_seed = reader.U8();
        if (reader.Failed() || weapon >= WEAPON_COUNT || !IsSane(origin) ||
            math::GetLength(direction) < 0.5f)
        {
            return;
        }
        player.weapon = static_cast<WeaponId>(weapon);
        // The client finishes its own reload a little before we hear its last shot: don't
        // turn away the first shot after it.
        if (player.reloadTimer > 0.0f && player.reloadTimer < 0.4f && player.reloadWeapon == player.weapon)
        {
            player.reloadTimer = 0.0f;
            player.ammo[weapon] = WeaponMagazine(player.weapon);
        }
        const Float tolerance = (player.infected ? VOMIT_COOLDOWN : GetWeaponDef(player.weapon).fireInterval) * 0.35f;
        if (player.fireCooldown > tolerance)
        {
            return;
        }
        player.fireCooldown = 0.0f;
        if (!world.CanFire(player))
        {
            return;
        }
        world.ConsumeShot(player);
        const FVec3 eye = World::PlayerEye(player);
        if (math::GetLength(origin - eye) > 2.5f)
        {
            origin = eye;
        }
        world.HostFire(player_id, origin, direction, pellet_seed);
        return;
    }
    case MessageType::CLIENT_THROW:
    {
        if (player_id < 0)
        {
            return;
        }
        Player &player = world.players[player_id];
        const UInt8 mine = reader.U8();
        FVec3 origin = reader.Vec3();
        const FVec3 direction = math::GetNormalized(reader.Vec3());
        if (reader.Failed() || !IsSane(origin) || math::GetLength(direction) < 0.5f)
        {
            return;
        }
        // Allow for the client's clock running a little ahead of ours.
        if (player.throwCooldown < 0.25f)
        {
            player.throwCooldown = 0.0f;
        }
        const FVec3 eye = EyePosition(player.move);
        if (math::GetLength(origin - eye) > 2.5f)
        {
            origin = eye;
        }
        world.HostThrow(player_id, mine != 0, origin, direction);
        return;
    }
    case MessageType::CLIENT_MELEE:
    {
        if (player_id < 0)
        {
            return;
        }
        Player &player = world.players[player_id];
        FVec3 origin = reader.Vec3();
        const FVec3 direction = math::GetNormalized(reader.Vec3());
        if (reader.Failed() || !IsSane(origin) || math::GetLength(direction) < 0.5f)
        {
            return;
        }
        if (player.meleeCooldown < 0.25f)
        {
            player.meleeCooldown = 0.0f;
        }
        const FVec3 eye = World::PlayerEye(player);
        if (math::GetLength(origin - eye) > 2.5f)
        {
            origin = eye;
        }
        world.HostMelee(player_id, origin, direction);
        return;
    }
    case MessageType::CLIENT_RESPAWN:
        if (player_id >= 0)
        {
            world.players[player_id].wantsRespawn = true;
        }
        return;
    case MessageType::BYE:
        HostRemovePeer(world, peer);
        return;
    default:
        return;
    }
}

std::vector<UInt8> Session::BuildSnapshot(const World &world) const
{
    ByteWriter writer;
    writer.U8(static_cast<UInt8>(MessageType::SNAPSHOT));
    writer.U8(static_cast<UInt8>(world.match.phase));
    writer.F32(world.match.timeRemaining);
    writer.U8(world.match.winner < 0 ? NO_PLAYER : static_cast<UInt8>(world.match.winner));
    writer.I16(world.settings.fragLimit);
    writer.F32(world.hazardClock);
    // Maws: head position, heading and mood, in hazard order.
    for (size_t h = 0; h < world.arena.hazards.size() && h < world.hazardStates.size(); ++h)
    {
        if (world.arena.hazards[h].kind == HazardKind::MAW)
        {
            writer.Vec3(world.hazardStates[h].position);
            writer.Angle(world.hazardStates[h].yaw);
            writer.U8(static_cast<UInt8>(world.hazardStates[h].maw));
            const HazardState &state = world.hazardStates[h];
            writer.U8(static_cast<UInt8>(static_cast<UInt8>(state.phase) | (state.gate ? 4 : 0) | (state.away ? 8 : 0) |
                                         (state.rageTimer > 0.0f ? 16 : 0)));
            writer.U8(static_cast<UInt8>(std::clamp(state.phaseTime * 100.0f, 0.0f, 255.0f)));
            writer.U16(static_cast<UInt16>(std::max<int>(state.health, 0)));
        }
    }
    // Monsters still in the arena.
    UInt8 monster_count = 0;
    for (const Monster &monster : world.monsters)
    {
        monster_count = static_cast<UInt8>(monster_count + (monster.dead ? 0 : 1));
    }
    writer.U8(monster_count);
    for (const Monster &monster : world.monsters)
    {
        if (monster.dead)
        {
            continue;
        }
        writer.U8(monster.id);
        writer.U8(static_cast<UInt8>(static_cast<UInt8>(monster.kind) | (static_cast<UInt8>(monster.phase) << 4) |
                                     (monster.gate ? 0x40 : 0) | (monster.airborne ? 0x80 : 0)));
        writer.U8(static_cast<UInt8>(std::clamp(monster.phaseTime * 100.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(std::clamp(monster.windup * 100.0f, 0.0f, 255.0f)));
        writer.Vec3(monster.move.position);
        writer.Vec3(monster.move.velocity);
        writer.Angle(monster.yaw);
        writer.Vec3(monster.aim);
    }
    writer.U8(static_cast<UInt8>(world.drops.size()));
    for (const Drop &drop : world.drops)
    {
        writer.U16(drop.id);
        writer.U8(static_cast<UInt8>(drop.kind));
        writer.Vec3(drop.landing);
        writer.U16(static_cast<UInt16>(std::clamp(drop.age * 100.0f, 0.0f, 65535.0f)));
    }

    UInt8 count = 0;
    for (const Player &player : world.players)
    {
        count = static_cast<UInt8>(count + (player.active ? 1 : 0));
    }
    writer.U8(count);
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        if (!player.active)
        {
            continue;
        }
        UInt8 flags = 0;
        flags |= player.alive ? FLAG_ALIVE : 0;
        flags |= player.control == PlayerControl::BOT ? FLAG_BOT : 0;
        flags |= player.move.onGround ? FLAG_GROUND : 0;
        flags |= player.fireFlash > 0.0f ? FLAG_FIRING : 0;
        flags |= player.infected ? FLAG_INFECTED : 0;
        flags |= player.reloadTimer > 0.0f && player.reloadWeapon == player.weapon ? FLAG_RELOADING : 0;
        writer.U8(static_cast<UInt8>(i));
        writer.U8(flags);
        writer.Vec3(player.move.position);
        writer.Vec3(player.move.velocity);
        writer.Angle(player.yaw);
        writer.Angle(player.pitch);
        writer.I16(player.health);
        writer.I16(player.armor);
        writer.U8(static_cast<UInt8>(player.weapon));
        UInt32 weapons = 0;
        for (int w = 0; w < WEAPON_COUNT; ++w)
        {
            weapons |= player.hasWeapon[w] ? (1U << w) : 0U;
        }
        writer.U32(weapons);
        for (int w = 0; w < WEAPON_COUNT; ++w)
        {
            writer.I16(player.ammo[w]);
        }
        writer.U8(static_cast<UInt8>(std::clamp<int>(player.grenades, 0, 255)));
        writer.U8(static_cast<UInt8>(std::clamp<int>(player.mines, 0, 255)));
        writer.I16(player.frags);
        writer.I16(player.deaths);
        writer.U8(player.spawnCount);
        writer.U8(static_cast<UInt8>(player.emote));
        writer.U8(static_cast<UInt8>(std::clamp(player.emoteTime * 20.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(std::clamp(player.danceTimer * 100.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(std::clamp(player.floatTimer * 50.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(std::clamp(player.shrinkTimer * 25.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(std::clamp(player.freezeTimer * 50.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(std::clamp(player.slipTimer * 100.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(std::clamp(player.slowTimer * 50.0f, 0.0f, 255.0f)));
        writer.U8(player.warpCount);
        writer.U8(static_cast<UInt8>(std::clamp(player.chickenTimer * 25.0f, 0.0f, 255.0f)));
        writer.U8(static_cast<UInt8>(player.power));
        writer.U8(static_cast<UInt8>(std::clamp(player.powerTimer * 10.0f, 0.0f, 255.0f)));
    }

    const size_t projectile_count = std::min<size_t>(world.projectiles.size(), 64);
    writer.U8(static_cast<UInt8>(projectile_count));
    for (size_t i = 0; i < projectile_count; ++i)
    {
        const Projectile &projectile = world.projectiles[i];
        writer.U16(projectile.id);
        writer.U8(projectile.owner);
        writer.U8(static_cast<UInt8>(
            static_cast<UInt8>(projectile.kind) | (projectile.resting ? 0x40 : 0) | (projectile.armed ? 0x80 : 0)
        ));
        writer.Vec3(projectile.position);
        writer.Vec3(projectile.velocity);
    }

    // Pickup availability as a 64-bit mask, written as two 32-bit halves.
    UInt64 pickup_mask = 0;
    for (size_t i = 0; i < world.pickups.size() && i < 64; ++i)
    {
        pickup_mask |= world.pickups[i].available ? (UInt64{1} << i) : UInt64{0};
    }
    writer.U32(static_cast<UInt32>(pickup_mask));
    writer.U32(static_cast<UInt32>(pickup_mask >> 32));

    const size_t event_count = std::min(world.eventLog.size(), MAX_SNAPSHOT_EVENTS);
    writer.U8(static_cast<UInt8>(event_count));
    for (size_t i = world.eventLog.size() - event_count; i < world.eventLog.size(); ++i)
    {
        const GameEvent &event = world.eventLog[i];
        writer.U16(event.sequence);
        writer.U8(static_cast<UInt8>(event.type));
        writer.U8(event.a);
        writer.U8(event.b);
        writer.U8(event.c);
        writer.Vec3(event.p0);
        writer.Vec3(event.p1);
    }
    return writer.data;
}

std::vector<UInt8> Session::BuildRoster(const World &world) const
{
    ByteWriter writer;
    writer.U8(static_cast<UInt8>(MessageType::ROSTER));
    UInt8 count = 0;
    for (const Player &player : world.players)
    {
        count = static_cast<UInt8>(count + (player.active ? 1 : 0));
    }
    writer.U8(count);
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        if (!player.active)
        {
            continue;
        }
        writer.U8(static_cast<UInt8>(i));
        writer.U8(player.control == PlayerControl::BOT ? 1 : 0);
        writer.U8(player.colorIndex);
        writer.U8(player.character);
        writer.U8(player.finisher);
        writer.String(player.name);
    }
    return writer.data;
}

void Session::ClientUpdate(World &world, const Float delta_seconds)
{
    world.time += delta_seconds;
    TransportEvent event;
    while (transport && transport->Poll(event))
    {
        if (event.type == TransportEventType::CONNECTED)
        {
            transportConnected = true;
            helloTimer = 0.0f;
        }
        else if (event.type == TransportEventType::DISCONNECTED)
        {
            transportConnected = false;
            if (state == SessionState::ACTIVE)
            {
                Fail("Connection to the host was lost");
            }
            else
            {
                Fail(transport->GetStatus());
            }
            return;
        }
        else
        {
            silenceTimer = 0.0f;
            ClientReceive(world, event.data);
        }
    }

    if (state == SessionState::CONNECTING)
    {
        connectTimer += delta_seconds;
        if (connectTimer > CONNECT_TIMEOUT)
        {
            Fail("Timed out while connecting");
            return;
        }
        if (transportConnected)
        {
            helloTimer -= delta_seconds;
            if (helloTimer <= 0.0f)
            {
                helloTimer = HELLO_INTERVAL;
                ByteWriter writer;
                writer.U8(static_cast<UInt8>(MessageType::HELLO));
                writer.U8(PROTOCOL_VERSION);
                writer.String(playerName);
                writer.U8(playerCharacter);
                writer.U8(playerFinisher);
                transport->Send(0, writer.data);
            }
        }
        return;
    }

    if (state != SessionState::ACTIVE)
    {
        return;
    }

    silenceTimer += delta_seconds;
    if (silenceTimer > SILENCE_TIMEOUT)
    {
        Fail("The host stopped responding");
        return;
    }

    stateTimer += delta_seconds;
    if (stateTimer >= CLIENT_STATE_INTERVAL && localPlayer >= 0)
    {
        stateTimer = 0.0f;
        const Player &player = world.players[localPlayer];
        ByteWriter writer;
        writer.U8(static_cast<UInt8>(MessageType::CLIENT_STATE));
        writer.U8(player.spawnCount);
        writer.Vec3(player.move.position);
        writer.Vec3(player.move.velocity);
        writer.Angle(player.yaw);
        writer.Angle(player.pitch);
        writer.U8(static_cast<UInt8>(player.weapon));
        writer.U8(player.move.onGround ? 1 : 0);
        writer.U8(static_cast<UInt8>(player.emote));
        writer.U8(player.warpCount);
        writer.U8(reloadRequests);
        transport->Send(0, writer.data);
    }
}

void Session::ClientReceive(World &world, const std::vector<UInt8> &data)
{
    if (data.empty())
    {
        return;
    }
    const auto type = static_cast<MessageType>(data[0]);
    switch (type)
    {
    case MessageType::WELCOME:
    {
        ByteReader reader(data.data(), data.size());
        reader.U8();
        const UInt8 id = reader.U8();
        const Int16 frag_limit = reader.I16();
        const Float time_limit = reader.F32();
        const UInt8 arena = reader.U8();
        const UInt8 mode = reader.U8();
        if (reader.Failed() || id >= MAX_PLAYERS || arena >= ARENA_COUNT || mode >= GAME_MODE_COUNT)
        {
            return;
        }
        if (state == SessionState::CONNECTING)
        {
            // The host picks the level.
            MatchSettings settings = world.settings;
            settings.arena = static_cast<ArenaId>(arena);
            settings.mode = static_cast<GameMode>(mode);
            world.Initialize(settings);
            localPlayer = id;
            world.settings.fragLimit = frag_limit;
            world.settings.timeLimitSeconds = time_limit;
            Player &player = world.players[id];
            player = Player{};
            player.active = true;
            player.control = PlayerControl::LOCAL;
            player.name = playerName;
            player.colorIndex = id;
            player.character = playerCharacter;
            player.finisher = playerFinisher;
            state = SessionState::ACTIVE;
            silenceTimer = 0.0f;
        }
        return;
    }
    case MessageType::REJECT:
    {
        ByteReader reader(data.data(), data.size());
        reader.U8();
        Fail(reader.String());
        return;
    }
    case MessageType::SNAPSHOT:
        if (state == SessionState::ACTIVE)
        {
            ApplySnapshot(world, data);
        }
        return;
    case MessageType::ROSTER:
        if (state == SessionState::ACTIVE)
        {
            ApplyRoster(world, data);
        }
        return;
    case MessageType::BYE:
        Fail("The host ended the match");
        return;
    default:
        return;
    }
}

void Session::ApplyRoster(World &world, const std::vector<UInt8> &data)
{
    ByteReader reader(data.data(), data.size());
    reader.U8();
    const UInt8 count = reader.U8();
    std::array<Bool, MAX_PLAYERS> listed{};
    for (int n = 0; n < count; ++n)
    {
        const UInt8 id = reader.U8();
        const UInt8 is_bot = reader.U8();
        const UInt8 color = reader.U8();
        const UInt8 character = reader.U8();
        const UInt8 finisher = reader.U8();
        const std::string name = reader.String();
        if (reader.Failed() || id >= MAX_PLAYERS)
        {
            return;
        }
        listed[id] = true;
        Player &player = world.players[id];
        if (!player.active)
        {
            player = Player{};
            player.active = true;
            player.control = PlayerControl::REPLICA;
        }
        if (id != localPlayer && is_bot == 0 && knownNames[id] != name)
        {
            messages.push_back(name + " is in the match");
        }
        knownNames[id] = name;
        player.name = name;
        player.colorIndex = color;
        player.character = character < CHARACTER_COUNT ? character : 0;
        player.finisher = finisher < FINISHER_COUNT ? finisher : 0;
        if (id != localPlayer)
        {
            player.control = is_bot != 0 ? PlayerControl::BOT : PlayerControl::REPLICA;
        }
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (!listed[i] && i != localPlayer && world.players[i].active)
        {
            world.players[i] = Player{};
            knownNames[i].clear();
        }
    }
}

void Session::ApplySnapshot(World &world, const std::vector<UInt8> &data)
{
    ByteReader reader(data.data(), data.size());
    reader.U8();
    const auto phase = static_cast<MatchPhase>(reader.U8());
    const Float time_remaining = reader.F32();
    const UInt8 winner = reader.U8();
    const Int16 frag_limit = reader.I16();
    const Float hazard_clock = reader.F32();
    if (world.hazardStates.size() != world.arena.hazards.size())
    {
        world.hazardStates.assign(world.arena.hazards.size(), HazardState{});
    }
    for (size_t h = 0; h < world.arena.hazards.size(); ++h)
    {
        if (world.arena.hazards[h].kind != HazardKind::MAW)
        {
            continue;
        }
        HazardState &maw = world.hazardStates[h];
        maw.position = reader.Vec3();
        maw.yaw = reader.Angle();
        const auto mood = static_cast<MawState>(reader.U8() % 3);
        if (mood != maw.maw)
        {
            maw.maw = mood;
            maw.timer = 0.0f;
        }
        const UInt8 coming = reader.U8();
        const Float phase_time = static_cast<Float>(reader.U8()) / 100.0f;
        maw.health = static_cast<Int16>(reader.U16());
        maw.rageTimer = (coming & 16) != 0 ? 1.0f : 0.0f;
        const auto phase = static_cast<MonsterPhase>(coming % 4);
        if (phase != maw.phase || std::fabs(phase_time - maw.phaseTime) > 0.2f)
        {
            maw.phaseTime = phase_time;
        }
        maw.phase = phase;
        maw.gate = (coming & 4) != 0;
        maw.away = (coming & 8) != 0;
    }
    const UInt8 monster_count = reader.U8();
    std::vector<Monster> monsters;
    for (int n = 0; n < monster_count; ++n)
    {
        Monster monster;
        monster.id = reader.U8();
        const UInt8 kind = reader.U8();
        monster.kind = static_cast<MonsterKind>((kind & 0x0F) % static_cast<int>(MonsterKind::COUNT));
        monster.phase = static_cast<MonsterPhase>(((kind >> 4) & 0x03) % 3);
        monster.gate = (kind & 0x40) != 0;
        monster.airborne = (kind & 0x80) != 0;
        monster.phaseTime = static_cast<Float>(reader.U8()) / 100.0f;
        monster.windup = static_cast<Float>(reader.U8()) / 100.0f;
        monster.move.position = reader.Vec3();
        monster.move.velocity = reader.Vec3();
        monster.yaw = reader.Angle();
        monster.aim = reader.Vec3();
        monster.renderPosition = monster.move.position;
        monster.renderYaw = monster.yaw;
        // Keep the smoothed drawing state of monsters we already know.
        for (const Monster &previous : world.monsters)
        {
            if (previous.id == monster.id && previous.kind == monster.kind)
            {
                monster.renderPosition = previous.renderPosition;
                monster.renderYaw = previous.renderYaw;
                if (monster.phase == previous.phase && std::fabs(monster.phaseTime - previous.phaseTime) < 0.15f)
                {
                    monster.phaseTime = previous.phaseTime;
                }
                break;
            }
        }
        monsters.push_back(monster);
    }
    const UInt8 drop_count = reader.U8();
    std::vector<Drop> drops;
    for (int n = 0; n < drop_count; ++n)
    {
        Drop drop;
        drop.id = reader.U16();
        drop.kind = static_cast<PickupKind>(reader.U8() % static_cast<int>(PickupKind::COUNT));
        drop.landing = reader.Vec3();
        drop.age = static_cast<Float>(reader.U16()) / 100.0f;
        drop.sky = IsMonsterGun(drop.kind) ? 0.0f : world.DropSky(drop.landing);
        drop.landed = World::DropHeight(drop) <= 0.0f;
        drops.push_back(drop);
    }
    if (reader.Failed())
    {
        return;
    }
    world.monsters = monsters;
    world.drops = drops;
    // Snapshots arrive in bursts; only snap the local hazard clock when it drifts noticeably.
    if (std::fabs(world.hazardClock - hazard_clock) > 0.08f)
    {
        world.hazardClock = hazard_clock;
    }
    world.match.phase = phase;
    world.match.timeRemaining = time_remaining;
    world.match.winner = winner == NO_PLAYER ? -1 : winner;
    world.settings.fragLimit = frag_limit;

    const UInt8 count = reader.U8();
    std::array<Bool, MAX_PLAYERS> seen{};
    for (int n = 0; n < count; ++n)
    {
        const UInt8 id = reader.U8();
        const UInt8 flags = reader.U8();
        const FVec3 position = reader.Vec3();
        const FVec3 velocity = reader.Vec3();
        const Float yaw = reader.Angle();
        const Float pitch = reader.Angle();
        const Int16 health = reader.I16();
        const Int16 armor = reader.I16();
        const UInt8 weapon = reader.U8();
        const UInt32 weapons = reader.U32();
        std::array<Int16, WEAPON_COUNT> ammo{};
        for (int w = 0; w < WEAPON_COUNT; ++w)
        {
            ammo[w] = reader.I16();
        }
        const Int16 grenades = reader.U8();
        const Int16 mines = reader.U8();
        const Int16 frags = reader.I16();
        const Int16 deaths = reader.I16();
        const UInt8 spawn_count = reader.U8();
        const UInt8 emote = reader.U8();
        const Float emote_time = static_cast<Float>(reader.U8()) / 20.0f;
        const Float dance = static_cast<Float>(reader.U8()) / 100.0f;
        const Float floating = static_cast<Float>(reader.U8()) / 50.0f;
        const Float shrink = static_cast<Float>(reader.U8()) / 25.0f;
        const Float freeze = static_cast<Float>(reader.U8()) / 50.0f;
        const Float slip = static_cast<Float>(reader.U8()) / 100.0f;
        const Float slow = static_cast<Float>(reader.U8()) / 50.0f;
        const UInt8 warp_count = reader.U8();
        const Float chicken = static_cast<Float>(reader.U8()) / 25.0f;
        const auto power = static_cast<PowerKind>(reader.U8() % static_cast<int>(PowerKind::COUNT));
        const Float power_time = static_cast<Float>(reader.U8()) / 10.0f;
        if (reader.Failed() || id >= MAX_PLAYERS)
        {
            return;
        }
        seen[id] = true;
        Player &player = world.players[id];
        const Bool alive = (flags & FLAG_ALIVE) != 0;
        if (!player.active)
        {
            player = Player{};
            player.active = true;
            player.control = (flags & FLAG_BOT) != 0 ? PlayerControl::BOT : PlayerControl::REPLICA;
            player.renderPosition = position;
            player.renderYaw = yaw;
        }
        std::array<Bool, WEAPON_COUNT> has_weapon{};
        for (int w = 0; w < WEAPON_COUNT; ++w)
        {
            has_weapon[w] = (weapons & (1U << w)) != 0;
        }

        if (id == localPlayer)
        {
            if (spawn_count != player.spawnCount)
            {
                player.move = MoveState{};
                player.move.position = position;
                player.move.onGround = true;
                player.yaw = yaw;
                player.pitch = 0.0f;
                player.renderPosition = position;
                // The host hands out a random gun to start with.
                player.weapon = static_cast<WeaponId>(weapon % WEAPON_COUNT);
                player.spawnCount = spawn_count;
                player.hasWeapon = has_weapon;
                player.ammo = ammo;
                player.reloadTimer = 0.0f;
            }
            // We count our own ammo and reloads; only a newly given gun takes the host's count.
            for (int w = 0; w < WEAPON_COUNT; ++w)
            {
                if (has_weapon[w] && !player.hasWeapon[w])
                {
                    player.ammo[w] = ammo[w];
                }
            }
            for (int w = 0; w < WEAPON_COUNT; ++w)
            {
                if (has_weapon[w] && !player.hasWeapon[w])
                {
                    player.weapon = static_cast<WeaponId>(w);
                }
            }
            player.hasWeapon = has_weapon;
            player.alive = alive;
            player.health = health;
            player.armor = armor;
            player.grenades = grenades;
            player.mines = mines;
            player.frags = frags;
            player.deaths = deaths;
            // The client runs its own emotes; the dance comes from the host.
            if (!alive || dance > 0.0f)
            {
                player.emote = Emote::NONE;
            }
            if (dance <= 0.0f || std::fabs(dance - player.danceTimer) > 0.15f)
            {
                player.danceTimer = alive ? dance : 0.0f;
            }
            // Status effects come from the host too.
            const auto sync = [alive](Float &timer, const Float value)
            {
                if (value <= 0.0f || std::fabs(value - timer) > 0.15f)
                {
                    timer = alive ? value : 0.0f;
                }
            };
            sync(player.floatTimer, floating);
            sync(player.shrinkTimer, shrink);
            sync(player.freezeTimer, freeze);
            sync(player.slipTimer, slip);
            sync(player.slowTimer, slow);
            sync(player.chickenTimer, chicken);
            player.infected = (flags & FLAG_INFECTED) != 0;
            sync(player.powerTimer, power_time);
            player.power = alive && power_time > 0.0f ? power : PowerKind::NONE;
            if (freeze > 0.0f)
            {
                player.emote = Emote::NONE;
            }
            // The host moved us (Switcheroo): take the new position.
            if (warp_count != player.warpCount)
            {
                player.warpCount = warp_count;
                player.move.position = position;
                player.move.velocity = velocity;
                player.move.onGround = false;
                player.renderPosition = position;
            }
            continue;
        }

        player.move.position = position;
        player.move.velocity = velocity;
        player.move.onGround = (flags & FLAG_GROUND) != 0;
        player.yaw = yaw;
        player.pitch = pitch;
        if (!player.alive && alive)
        {
            player.renderPosition = position;
        }
        player.alive = alive;
        player.health = health;
        player.armor = armor;
        player.weapon = static_cast<WeaponId>(weapon % WEAPON_COUNT);
        player.hasWeapon = has_weapon;
        player.ammo = ammo;
        player.grenades = grenades;
        player.mines = mines;
        player.frags = frags;
        player.deaths = deaths;
        player.spawnCount = spawn_count;
        player.lastHeard = world.time;
        player.emote = static_cast<Emote>(emote % EMOTE_COUNT);
        if (player.emote == Emote::NONE || std::fabs(player.emoteTime - emote_time) > 0.2f)
        {
            player.emoteTime = emote_time;
        }
        player.danceTimer = dance;
        player.floatTimer = floating;
        player.shrinkTimer = shrink;
        player.freezeTimer = freeze;
        player.slipTimer = slip;
        player.slowTimer = slow;
        player.infected = (flags & FLAG_INFECTED) != 0;
        player.chickenTimer = chicken;
        player.power = power;
        player.powerTimer = power_time;
        if (player.warpCount != warp_count)
        {
            player.warpCount = warp_count;
            player.renderPosition = position;
        }
        if ((flags & FLAG_FIRING) != 0)
        {
            player.fireFlash = 0.08f;
        }
        // Reloading: the animation runs here from when we first hear of it.
        if ((flags & FLAG_RELOADING) == 0 || !alive)
        {
            player.reloadTimer = 0.0f;
        }
        else if (player.reloadTimer <= 0.0f || player.reloadWeapon != player.weapon)
        {
            player.reloadWeapon = player.weapon;
            player.reloadTimer = WeaponReloadTime(player.weapon);
        }
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (!seen[i] && i != localPlayer && world.players[i].active)
        {
            world.players[i] = Player{};
        }
    }

    const UInt8 projectile_count = reader.U8();
    std::vector<Projectile> projectiles;
    for (int n = 0; n < projectile_count; ++n)
    {
        Projectile projectile;
        projectile.id = reader.U16();
        projectile.owner = reader.U8();
        const UInt8 kind = reader.U8();
        projectile.kind = static_cast<ProjectileKind>((kind & 0x3F) % static_cast<int>(ProjectileKind::COUNT));
        projectile.resting = (kind & 0x40) != 0;
        projectile.armed = (kind & 0x80) != 0;
        projectile.position = reader.Vec3();
        projectile.velocity = reader.Vec3();
        projectile.life = 1.0f;
        // Keep the client-side age so mines and grenades blink smoothly across snapshots.
        for (const Projectile &previous : world.projectiles)
        {
            if (previous.id == projectile.id)
            {
                projectile.age = previous.age;
                break;
            }
        }
        projectiles.push_back(projectile);
    }
    const UInt64 pickup_low = reader.U32();
    const UInt64 pickup_mask = pickup_low | (static_cast<UInt64>(reader.U32()) << 32);
    if (reader.Failed())
    {
        return;
    }
    world.projectiles = projectiles;
    for (size_t i = 0; i < world.pickups.size() && i < 64; ++i)
    {
        world.pickups[i].available = (pickup_mask & (UInt64{1} << i)) != 0;
    }

    const UInt8 event_count = reader.U8();
    UInt16 newest = lastEventSequence;
    for (int n = 0; n < event_count; ++n)
    {
        GameEvent event;
        event.sequence = reader.U16();
        event.type = static_cast<EventType>(reader.U8());
        event.a = reader.U8();
        event.b = reader.U8();
        event.c = reader.U8();
        event.p0 = reader.Vec3();
        event.p1 = reader.Vec3();
        event.time = world.time;
        if (reader.Failed())
        {
            return;
        }
        const auto delta = static_cast<Int16>(event.sequence - lastEventSequence);
        if (static_cast<Int16>(event.sequence - newest) > 0)
        {
            newest = event.sequence;
        }
        if (!hasEventSequence || delta <= 0)
        {
            continue;
        }
        if (event.type == EventType::SHOT && event.a == localPlayer)
        {
            continue;
        }
        if (event.type == EventType::IMPULSE)
        {
            if (event.a == localPlayer && localPlayer >= 0)
            {
                Player &player = world.players[localPlayer];
                player.move.velocity = player.move.velocity + event.p0;
                if (event.p0.y > 0.5f)
                {
                    player.move.onGround = false;
                }
            }
            continue;
        }
        world.newEvents.push_back(event);
    }
    lastEventSequence = newest;
    hasEventSequence = true;
}

void Session::SendFire(
    const WeaponId weapon, const FVec3 &origin, const FVec3 &direction, const UInt8 pellet_seed
)
{
    if (mode != SessionMode::CLIENT || state != SessionState::ACTIVE || !transport)
    {
        return;
    }
    ByteWriter writer;
    writer.U8(static_cast<UInt8>(MessageType::CLIENT_FIRE));
    writer.U8(static_cast<UInt8>(weapon));
    writer.Vec3(origin);
    writer.Vec3(direction);
    writer.U8(pellet_seed);
    transport->Send(0, writer.data);
}

void Session::SendThrow(const Bool mine, const FVec3 &origin, const FVec3 &direction)
{
    if (mode != SessionMode::CLIENT || state != SessionState::ACTIVE || !transport)
    {
        return;
    }
    ByteWriter writer;
    writer.U8(static_cast<UInt8>(MessageType::CLIENT_THROW));
    writer.U8(mine ? 1 : 0);
    writer.Vec3(origin);
    writer.Vec3(direction);
    transport->Send(0, writer.data);
}

void Session::SendMelee(const FVec3 &origin, const FVec3 &direction)
{
    if (mode != SessionMode::CLIENT || state != SessionState::ACTIVE || !transport)
    {
        return;
    }
    ByteWriter writer;
    writer.U8(static_cast<UInt8>(MessageType::CLIENT_MELEE));
    writer.Vec3(origin);
    writer.Vec3(direction);
    transport->Send(0, writer.data);
}

void Session::SendRespawnRequest()
{
    if (mode != SessionMode::CLIENT || state != SessionState::ACTIVE || !transport)
    {
        return;
    }
    transport->Send(0, SingleByte(MessageType::CLIENT_RESPAWN));
}
} // namespace evo::net
