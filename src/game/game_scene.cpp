#include "game/game_scene.h"
#include "game/bot.h"
#include "platform_bridge.h"

#include "input/keyboard.h"
#include "input/manager.h"
#include "input/mouse.h"
#include "input/mouse_capture.h"
#include "os/browser.h"
#include "window/window_manager.h"

#include "compiled/warning_off.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
constexpr Float MAX_DELTA = 0.05f;
constexpr Float LOOK_SCALE = 0.0022f;
constexpr Float DOUBLE_TAP_WINDOW = 0.25f;
constexpr Float MAX_PITCH = 1.5f;
constexpr Float WALL_RUN_CAMERA_TILT = 0.14f;
constexpr int DEMO_BOTS = 6;

Float *globalWheel = nullptr;
// Letters typed since the last update (for the character unlock codes).
std::string *globalTyped = nullptr;
std::vector<UInt32> *globalKeys = nullptr;

Float HorizontalToVerticalFov(const Float horizontal_degrees, const Float aspect)
{
    const Float horizontal = horizontal_degrees * math::PI / 180.0f;
    return 2.0f * std::atan(std::tan(horizontal * 0.5f) / aspect) * 180.0f / math::PI;
}

Sound PickupSound(const PickupKind kind)
{
    switch (kind)
    {
    case PickupKind::HEALTH:
    case PickupKind::MEGA_HEALTH:
        return Sound::PICKUP_HEALTH;
    case PickupKind::ARMOR:
        return Sound::PICKUP_ARMOR;
    case PickupKind::WEAPON_NOVA:
    case PickupKind::WEAPON_RAIL:
    case PickupKind::WEAPON_SCATTER:
    case PickupKind::WEAPON_DUBSTEP:
    case PickupKind::WEAPON_PEEL:
    case PickupKind::WEAPON_CRICKET:
    case PickupKind::WEAPON_GRAV:
    case PickupKind::WEAPON_SHRINK:
    case PickupKind::WEAPON_SWAP:
    case PickupKind::WEAPON_SINGULARITY:
    case PickupKind::WEAPON_FREEZE:
    case PickupKind::WEAPON_CLUCKER:
    case PickupKind::WEAPON_BEES:
    case PickupKind::WEAPON_ANVIL:
    case PickupKind::WEAPON_POLYMORPH:
    case PickupKind::WEAPON_BOWLING:
    case PickupKind::WEAPON_GAZE:
    case PickupKind::WEAPON_BUDDY:
    case PickupKind::WEAPON_JELLY:
        return Sound::PICKUP_WEAPON;
    case PickupKind::POWER_TITAN:
    case PickupKind::POWER_RAMPAGE:
    case PickupKind::POWER_OVERKILL:
    case PickupKind::POWER_LASER:
    case PickupKind::POWER_GLUTTON:
    case PickupKind::POWER_METEOR:
    case PickupKind::POWER_MAW:
        return Sound::POWERUP;
    default:
        return Sound::PICKUP_AMMO;
    }
}

} // namespace

FVec3 PickupColor(const PickupKind kind)
{
    switch (kind)
    {
    case PickupKind::HEALTH:
        return {1.0f, 0.25f, 0.25f};
    case PickupKind::MEGA_HEALTH:
        return {0.3f, 0.6f, 1.0f};
    case PickupKind::ARMOR:
        return {1.0f, 0.8f, 0.2f};
    case PickupKind::WEAPON_NOVA:
    case PickupKind::AMMO_NOVA:
        return GetWeaponDef(WeaponId::NOVA).color;
    case PickupKind::WEAPON_RAIL:
    case PickupKind::AMMO_RAIL:
        return GetWeaponDef(WeaponId::RAIL).color;
    case PickupKind::WEAPON_SCATTER:
    case PickupKind::AMMO_SCATTER:
        return GetWeaponDef(WeaponId::SCATTER).color;
    case PickupKind::WEAPON_DUBSTEP:
    case PickupKind::AMMO_DUBSTEP:
        return GetWeaponDef(WeaponId::DUBSTEP).color;
    case PickupKind::WEAPON_PEEL:
    case PickupKind::AMMO_PEEL:
        return GetWeaponDef(WeaponId::PEEL).color;
    case PickupKind::WEAPON_CRICKET:
    case PickupKind::AMMO_CRICKET:
        return GetWeaponDef(WeaponId::CRICKET).color;
    case PickupKind::WEAPON_GRAV:
        return GetWeaponDef(WeaponId::GRAV).color;
    case PickupKind::WEAPON_SHRINK:
        return GetWeaponDef(WeaponId::SHRINK).color;
    case PickupKind::WEAPON_SWAP:
        return GetWeaponDef(WeaponId::SWAP).color;
    case PickupKind::WEAPON_SINGULARITY:
        return GetWeaponDef(WeaponId::SINGULARITY).color;
    case PickupKind::WEAPON_FREEZE:
        return GetWeaponDef(WeaponId::FREEZE).color;
    case PickupKind::WEAPON_CLUCKER:
        return GetWeaponDef(WeaponId::CLUCKER).color;
    case PickupKind::WEAPON_BEES:
        return GetWeaponDef(WeaponId::BEES).color;
    case PickupKind::WEAPON_ANVIL:
        return GetWeaponDef(WeaponId::ANVIL).color;
    case PickupKind::WEAPON_POLYMORPH:
        return GetWeaponDef(WeaponId::POLYMORPH).color;
    case PickupKind::WEAPON_BOWLING:
        return GetWeaponDef(WeaponId::BOWLING).color;
    case PickupKind::WEAPON_GAZE:
        return GetWeaponDef(WeaponId::GAZE).color;
    case PickupKind::WEAPON_BUDDY:
        return GetWeaponDef(WeaponId::BUDDY).color;
    case PickupKind::WEAPON_JELLY:
        return GetWeaponDef(WeaponId::JELLY).color;
    case PickupKind::POWER_TITAN:
    case PickupKind::POWER_RAMPAGE:
    case PickupKind::POWER_OVERKILL:
    case PickupKind::POWER_LASER:
    case PickupKind::POWER_GLUTTON:
    case PickupKind::POWER_METEOR:
    case PickupKind::POWER_MAW:
        return PowerColor(PowerOf(kind));
    case PickupKind::GRENADES:
        return DamageSourceColor(DamageSource::GRENADE);
    case PickupKind::MINES:
        return DamageSourceColor(DamageSource::MINE);
    default:
        return GetWeaponDef(WeaponId::RIFLE).color;
    }
}

GameScene::GameScene()
{
    LoadOptions();
    world.Initialize(options.match);
    rendererReady = renderer.Initialize();
    if (rendererReady)
    {
        for (int i = 0; i < CHARACTER_COUNT; ++i)
        {
            const CharacterInfo &info = GetCharacterInfo(static_cast<CharacterId>(i));
            rigs[static_cast<size_t>(i)].Load(std::string("game://characters/") + info.model + ".glb", info.height);
        }
        for (int i = 0; i < WEAPON_COUNT; ++i)
        {
            weaponModels[static_cast<size_t>(i)].Load(std::string("game://models/") +
                                                      WeaponModelName(static_cast<WeaponId>(i)) + ".glb");
        }
        grenadeModel.Load("game://models/grenade.glb");
        mineModel.Load("game://models/mine.glb");
        healthModel.Load("game://models/health.glb");
        armorModel.Load("game://models/armor.glb");
        ammoModel.Load("game://models/ammo.glb");
        hiltModel.Load("game://models/hilt.glb");
    }
    effects.SetGore(options.gore);
    sfx.Initialize();
    sfx.SetMasterVolume(options.volume);
    joinAddress = bridge::JoinCodeFromUrl();
    if (joinAddress.empty() && !net::UsesRoomCodes())
    {
        joinAddress = "127.0.0.1:" + net::DefaultHostAddress();
    }
    hostAddress = net::DefaultHostAddress();
    InitializeUi();
    // The mouse wheel switches weapons.
    globalWheel = &wheel;
    globalTyped = &typedLetters;
    globalKeys = &consoleKeys;
    window::Manager::GetInstance()->AddWindowMessageListener(
        [](const window::WindowMessage message)
        {
            const auto *event = static_cast<const SDL_Event *>(message.backendData);
            if (event != nullptr && event->type == SDL_EVENT_MOUSE_WHEEL && globalWheel != nullptr)
            {
                *globalWheel += event->wheel.y;
            }
            if (event != nullptr && event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
                globalTyped != nullptr && event->key.key >= SDLK_A && event->key.key <= SDLK_Z)
            {
                globalTyped->push_back(static_cast<Char>('a' + (event->key.key - SDLK_A)));
            }
            if (event != nullptr && event->type == SDL_EVENT_KEY_DOWN && globalKeys != nullptr)
            {
                const Bool shift = (event->key.mod & SDL_KMOD_SHIFT) != 0;
                globalKeys->push_back(static_cast<UInt32>(event->key.key) | (shift ? 0x80000000u : 0u));
            }
        }
    );
    StartDemo();
}

GameScene::~GameScene()
{
    session.Shutdown(world);
    globalWheel = nullptr;
    globalTyped = nullptr;
    globalKeys = nullptr;
    ui.Shutdown();
}

void GameScene::LoadOptions()
{
    char default_name[32];
    std::snprintf(
        default_name, sizeof(default_name), "Player%03u",
        math::GetHash(static_cast<UInt32>(SDL_GetTicks())) % 1000
    );
    options.name = bridge::LoadSetting("name", default_name);
    bindings = Bindings::Load();
    options.sensitivity = std::strtof(bridge::LoadSetting("sensitivity", "1.0").c_str(), nullptr);
    options.fieldOfView = std::strtof(bridge::LoadSetting("fov", "100").c_str(), nullptr);
    options.volume = std::strtof(bridge::LoadSetting("volume", "0.8").c_str(), nullptr);
    options.invertY = bridge::LoadSetting("invertY", "0") == "1";
    options.gore = bridge::LoadSetting("gore", "1") == "1";
    options.match.arena = static_cast<ArenaId>(
        std::clamp(std::atoi(bridge::LoadSetting("arena", "0").c_str()), 0, ARENA_COUNT - 1)
    );
    options.match.mode = static_cast<GameMode>(
        std::clamp(std::atoi(bridge::LoadSetting("mode", "0").c_str()), 0, GAME_MODE_COUNT - 1)
    );
    options.match.botCount = std::atoi(bridge::LoadSetting("bots", "4").c_str());
    options.match.botSkill = std::strtof(bridge::LoadSetting("botSkill", "0.3").c_str(), nullptr);
    options.match.fragLimit = static_cast<Int16>(std::atoi(bridge::LoadSetting("fragLimit", "15").c_str()));
    options.match.timeLimitSeconds = std::strtof(bridge::LoadSetting("timeLimit", "480").c_str(), nullptr);

    options.sensitivity = math::Clamp(options.sensitivity, 0.1f, 5.0f);
    options.fieldOfView = math::Clamp(options.fieldOfView, 80.0f, 120.0f);
    options.volume = math::Clamp(options.volume, 0.0f, 1.0f);
    options.match.botCount = std::clamp(options.match.botCount, 0, MAX_PLAYERS - 1);
    options.match.botSkill = math::Clamp(options.match.botSkill, 0.0f, 1.0f);
    options.match.fragLimit = std::clamp<Int16>(options.match.fragLimit, 5, 100);
    options.match.timeLimitSeconds = math::Clamp(options.match.timeLimitSeconds, 120.0f, 1800.0f);

    unlocks.Load();
    character = CharacterFromIndex(std::atoi(bridge::LoadSetting("character", "0").c_str()));
    if (!unlocks.IsUnlocked(character))
    {
        character = CharacterId::TROOPER;
    }
    session.playerCharacter = static_cast<UInt8>(character);
    finisher = FinisherFromIndex(std::atoi(bridge::LoadSetting("finisher", "0").c_str()));
    session.playerFinisher = static_cast<UInt8>(finisher);
}

void GameScene::SaveOptions() const
{
    bridge::SaveSetting("name", options.name);
    bridge::SaveSetting("sensitivity", std::to_string(options.sensitivity));
    bridge::SaveSetting("fov", std::to_string(options.fieldOfView));
    bridge::SaveSetting("volume", std::to_string(options.volume));
    bridge::SaveSetting("invertY", options.invertY ? "1" : "0");
    bridge::SaveSetting("gore", options.gore ? "1" : "0");
    bridge::SaveSetting("arena", std::to_string(static_cast<int>(options.match.arena)));
    bridge::SaveSetting("mode", std::to_string(static_cast<int>(options.match.mode)));
    bridge::SaveSetting("bots", std::to_string(options.match.botCount));
    bridge::SaveSetting("botSkill", std::to_string(options.match.botSkill));
    bridge::SaveSetting("fragLimit", std::to_string(options.match.fragLimit));
    bridge::SaveSetting("timeLimit", std::to_string(options.match.timeLimitSeconds));
    bridge::SaveSetting("character", std::to_string(static_cast<int>(character)));
    bridge::SaveSetting("finisher", std::to_string(static_cast<int>(finisher)));
}

void GameScene::SelectFinisher(const FinisherId picked)
{
    if (picked != finisher)
    {
        sfx.Play(Sound::SWITCH, 0.7f);
    }
    finisher = picked;
    session.playerFinisher = static_cast<UInt8>(picked);
    if (Player *local = session.localPlayer >= 0 && session.localPlayer < MAX_PLAYERS
                            ? &world.players[session.localPlayer]
                            : nullptr;
        local != nullptr && local->active && session.mode != net::SessionMode::CLIENT)
    {
        local->finisher = static_cast<UInt8>(picked);
    }
    SaveOptions();
}

void GameScene::SelectCharacter(const CharacterId picked)
{
    if (!unlocks.IsUnlocked(picked))
    {
        sfx.Play(Sound::EMPTY, 0.6f);
        return;
    }
    if (picked != character)
    {
        sfx.Play(Sound::SWITCH, 0.7f);
    }
    character = picked;
    session.playerCharacter = static_cast<UInt8>(picked);
    if (Player *local = session.localPlayer >= 0 && session.localPlayer < MAX_PLAYERS
                            ? &world.players[session.localPlayer]
                            : nullptr;
        local != nullptr && local->active && session.mode != net::SessionMode::CLIENT)
    {
        local->character = static_cast<UInt8>(picked);
    }
    SaveOptions();
}

void GameScene::TypeLetter(const Char letter)
{
    const CharacterId unlocked = unlocks.Type(letter);
    if (unlocked == CharacterId::COUNT)
    {
        return;
    }
    unlockedAt = realTime;
    sfx.Play(Sound::POWERUP, 1.0f);
    sfx.Play(Sound::AIRHORN, 0.5f);
    const std::string text = std::string("UNLOCKED: ") + GetCharacterInfo(unlocked).name + "!";
    ui.State().unlockText = text;
    notices.emplace_back(text, realTime);
    SelectCharacter(unlocked);
}

InputFrame GameScene::ReadInput(const Float delta_seconds)
{
    InputFrame frame;
    const input::Keyboard *keyboard = nullptr;
    if (auto found = input::Manager::GetInstance()->GetKeyboard(); found.has_value())
    {
        keyboard = found.value();
    }
    const input::Mouse *mouse = nullptr;
    if (auto found = input::Manager::GetInstance()->GetMouse(0); found.has_value())
    {
        mouse = found.value();
    }
    // Typing a name, a room code or into the console: the keyboard doesn't play.
    const Bool typing = IsTypingInUi() || consoleOpen;
    const auto held = [&](const Binding binding)
    {
        if (binding >= MOUSE_BINDING)
        {
            return mouse != nullptr && !consoleOpen &&
                   input::isButtonDown(*mouse, static_cast<input::MouseButton>(binding - MOUSE_BINDING));
        }
        return binding > 0 && keyboard != nullptr && !typing &&
               input::IsKeyDown(*keyboard, static_cast<input::KeyboardKey>(binding));
    };
    std::array<Bool, ACTION_COUNT> down{};
    for (int a = 0; a < ACTION_COUNT; ++a)
    {
        for (const Binding binding : bindings.Of(static_cast<Action>(a)))
        {
            down[static_cast<size_t>(a)] = down[static_cast<size_t>(a)] || held(binding);
        }
    }
    const Bool escape_down = held(static_cast<Binding>(input::KeyboardKey::Escape));
    const Bool escape_pressed = escape_down && !previousEscape;
    previousEscape = escape_down;
    const auto is_down = [&](const Action action) { return down[static_cast<size_t>(action)]; };
    const auto pressed = [&](const Action action)
    { return down[static_cast<size_t>(action)] && !previousActions[static_cast<size_t>(action)]; };
    const auto finish = [&]() { previousActions = down; };

    Float dx = 0.0f;
    Float dy = 0.0f;
    input::TakeMouseDelta(dx, dy);
    if (consoleOpen)
    {
        dx = 0.0f;
        dy = 0.0f;
    }

    if (rebinding.action >= 0)
    {
        // Changing a binding in the menu: the next key or mouse button pressed is the new one.
        // The click on the binding itself is still held at first, so wait for everything to let go.
        Binding first = NO_BINDING;
        Bool anything = false;
        for (int k = 1; k < static_cast<int>(input::KeyboardKey::Count); ++k)
        {
            if (held(k))
            {
                anything = true;
                first = first == NO_BINDING ? k : first;
            }
        }
        for (int m = 0; m < static_cast<int>(input::MouseButton::Count); ++m)
        {
            if (held(MOUSE_BINDING + m))
            {
                anything = true;
                first = first == NO_BINDING ? MOUSE_BINDING + m : first;
            }
        }
        if (rebinding.waitRelease)
        {
            rebinding.waitRelease = anything;
        }
        else if (first != NO_BINDING)
        {
            const auto action = static_cast<Action>(rebinding.action);
            if (first == static_cast<Binding>(input::KeyboardKey::Escape))
            {
                // Cancelled.
            }
            else if (first == static_cast<Binding>(input::KeyboardKey::Backspace) ||
                     first == static_cast<Binding>(input::KeyboardKey::Delete))
            {
                bindings.Assign(action, rebinding.slot, NO_BINDING);
                bindings.Save();
            }
            else
            {
                bindings.Assign(action, rebinding.slot, first);
                bindings.Save();
            }
            rebinding = Rebinding{};
            // The key that ended it is still down: don't let it count as a press when released.
            previousEscape = true;
        }
        finish();
        // Whatever was pressed doesn't play: no fire, no menu toggle.
        for (Bool &d : previousActions)
        {
            d = true;
        }
        return frame;
    }

    frame.lookX = dx;
    frame.lookY = dy;

    const Bool fire = is_down(Action::FIRE);
    frame.forward = (is_down(Action::FORWARD) ? 1.0f : 0.0f) - (is_down(Action::BACK) ? 1.0f : 0.0f);
    frame.right = (is_down(Action::RIGHT) ? 1.0f : 0.0f) - (is_down(Action::LEFT) ? 1.0f : 0.0f);
    frame.jump = pressed(Action::JUMP);
    frame.sprint = is_down(Action::SPRINT);
    frame.fireHeld = fire;
    frame.firePressed = pressed(Action::FIRE);
    frame.scoreboard = is_down(Action::SCOREBOARD);
    frame.escape = escape_pressed;
    frame.lastWeapon = pressed(Action::LAST_WEAPON);
    for (int w = 0; w < 10; ++w)
    {
        if (pressed(static_cast<Action>(static_cast<int>(Action::WEAPON_1) + w)))
        {
            frame.selectSlot = w;
            break;
        }
    }
    frame.melee = pressed(Action::MELEE);
    frame.reload = pressed(Action::RELOAD);
    frame.throwGrenade = pressed(Action::GRENADE);
    frame.placeMine = pressed(Action::MINE) && !frame.throwGrenade;
    static_assert(static_cast<int>(Action::EMOTE_6) - static_cast<int>(Action::EMOTE_1) + 1 == EMOTE_COUNT - 1);
    for (int e = 0; e < EMOTE_COUNT - 1; ++e)
    {
        if (pressed(static_cast<Action>(static_cast<int>(Action::EMOTE_1) + e)))
        {
            frame.emote = static_cast<Emote>(e + 1);
        }
    }
    if (pressed(Action::EMOTE_RANDOM))
    {
        frame.emote = static_cast<Emote>(1 + static_cast<int>(realTime * 997.0f) % (EMOTE_COUNT - 1));
    }
    if (wheel >= 1.0f || wheel <= -1.0f)
    {
        frame.cycleWeapon = wheel > 0.0f ? -1 : 1;
        wheel = 0.0f;
    }

    const Action tap_keys[4] = {Action::FORWARD, Action::BACK, Action::LEFT, Action::RIGHT};
    const DodgeDirection tap_directions[4] = {DodgeDirection::FORWARD, DodgeDirection::BACK, DodgeDirection::LEFT,
                                              DodgeDirection::RIGHT};
    for (int i = 0; i < 4; ++i)
    {
        if (!pressed(tap_keys[i]))
        {
            continue;
        }
        if (realTime - lastTapTime[i] < DOUBLE_TAP_WINDOW)
        {
            frame.dodge = tap_directions[i];
            lastTapTime[i] = -10.0f;
        }
        else
        {
            lastTapTime[i] = realTime;
        }
    }
    if (pressed(Action::DODGE) && frame.dodge == DodgeDirection::NONE)
    {
        if (std::fabs(frame.right) > std::fabs(frame.forward))
        {
            frame.dodge = frame.right > 0.0f ? DodgeDirection::RIGHT : DodgeDirection::LEFT;
        }
        else
        {
            frame.dodge = frame.forward < 0.0f ? DodgeDirection::BACK : DodgeDirection::FORWARD;
        }
    }

    finish();
    static_cast<void>(delta_seconds);
    return frame;
}

void GameScene::StartDemo()
{
    session.Shutdown(world);
    MatchSettings demo;
    demo.botCount = DEMO_BOTS;
    demo.botSkill = 0.55f;
    demo.fragLimit = 1000;
    demo.timeLimitSeconds = 100000.0f;
    demo.arena = options.match.arena;
    demo.mode = options.match.mode;
    world.Initialize(demo);
    for (int i = 0; i < DEMO_BOTS; ++i)
    {
        world.AddPlayer(BotName(i), PlayerControl::BOT, -1);
    }
    world.TakeNewEvents();
    effects.Clear();
    screen = Screen::MAIN_MENU;
    menuOpen = false;
}

void GameScene::SelectMode(const GameMode mode)
{
    if (mode == options.match.mode)
    {
        return;
    }
    options.match.mode = mode;
    SaveOptions();
    if (mode == GameMode::INFECTED)
    {
        SelectArena(ArenaId::QUARANTINE);
    }
}

void GameScene::SelectArena(const ArenaId arena)
{
    if (arena == options.match.arena)
    {
        return;
    }
    options.match.arena = arena;
    SaveOptions();
    // The menu backdrop shows the chosen level.
    if (screen == Screen::MAIN_MENU)
    {
        StartDemo();
    }
}

void GameScene::EnterMatch()
{
    world.TakeNewEvents();
    effects.Clear();
    feed.clear();
    notices.clear();
    banner = Banner{};
    pickupBanner = Banner{};
    hitMarker = 0.0f;
    damageFlash = 0.0f;
    jumpscareBy = -1;
    hurtEdges = {};
    hurtRoll = 0.0f;
    hurtPitch = 0.0f;
    fireArmed = false;
    menuOpen = false;
    wasCaptured = false;
    screen = Screen::IN_MATCH;
    SaveOptions();
    if (const Player *player = LocalPlayer())
    {
        cameraYaw = player->yaw;
    }
}

void GameScene::StartOffline()
{
    session.StartOffline(world, options.match, options.name);
    EnterMatch();
    banner = Banner{"INSTANT ACTION", "First to " + std::to_string(options.match.fragLimit) + " frags wins",
                    {1.0f, 0.6f, 0.2f}, realTime + 3.0f};
}

void GameScene::StartHost()
{
    roomCode = net::UsesRoomCodes() ? net::DefaultHostAddress() : hostAddress;
    if (!session.StartHost(world, options.match, options.name, roomCode))
    {
        errorMessage = session.failureReason;
        StartDemo();
        return;
    }
    EnterMatch();
    banner = Banner{"MATCH HOSTED", net::UsesRoomCodes() ? "Room code " + roomCode : "UDP port " + roomCode,
                    {0.4f, 0.9f, 1.0f}, realTime + 4.0f};
}

void GameScene::StartJoin()
{
    std::string address = joinAddress;
    address.erase(std::remove(address.begin(), address.end(), ' '), address.end());
    if (address.empty())
    {
        errorMessage = net::UsesRoomCodes() ? "Enter a room code first" : "Enter a host address first";
        return;
    }
    if (net::UsesRoomCodes())
    {
        std::transform(address.begin(), address.end(), address.begin(), ::toupper);
    }
    SaveOptions();
    if (!session.StartClient(world, options.name, address))
    {
        errorMessage = session.failureReason;
        StartDemo();
        return;
    }
    effects.Clear();
    screen = Screen::CONNECTING;
}

void GameScene::LeaveMatch(const std::string &reason)
{
    errorMessage = reason;
    StartDemo();
}

Bool GameScene::IsLocal(const int player_id) const
{
    return screen == Screen::IN_MATCH && player_id >= 0 && player_id == session.localPlayer;
}

const Player *GameScene::LocalPlayer() const
{
    if (screen != Screen::IN_MATCH || session.localPlayer < 0)
    {
        return nullptr;
    }
    const Player &player = world.players[session.localPlayer];
    return player.active ? &player : nullptr;
}

std::string GameScene::PlayerName(const int player_id) const
{
    if (player_id < 0 || player_id >= MAX_PLAYERS)
    {
        return "World";
    }
    const std::string &name = world.players[player_id].name;
    return name.empty() ? "Player" : name;
}

std::vector<int> GameScene::RankedPlayers() const
{
    std::vector<int> ranked;
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (world.players[i].active)
        {
            ranked.push_back(i);
        }
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [this](const int a, const int b)
                     {
                         const Player &pa = world.players[a];
                         const Player &pb = world.players[b];
                         if (pa.frags != pb.frags)
                         {
                             return pa.frags > pb.frags;
                         }
                         return pa.deaths < pb.deaths;
                     });
    return ranked;
}

void GameScene::Update(const double elapsed_seconds)
{
    const Float delta_seconds =
        math::Clamp(static_cast<Float>(elapsed_seconds), 0.0005f, MAX_DELTA);
    realTime += delta_seconds;
    UpdateConsole();
    ApplyBotSwitches();
    const InputFrame input = ReadInput(delta_seconds);
    // Unlock codes are typed anywhere, as long as it isn't into a text box or the console.
    const Bool typing = IsTypingInUi() || consoleOpen;
    for (const Char letter : typedLetters)
    {
        if (!typing)
        {
            TypeLetter(letter);
        }
    }
    typedLetters.clear();

    if (screen == Screen::MAIN_MENU && !autoStartDone && realTime > 1.0f)
    {
        autoStartDone = true;
        if (const Char *mode = std::getenv("EVO_AUTOSTART"); mode != nullptr)
        {
            if (std::string(mode) == "offline")
            {
                StartOffline();
            }
            else if (std::string(mode) == "host")
            {
                StartHost();
            }
            else if (std::string(mode).rfind("join:", 0) == 0)
            {
                joinAddress = std::string(mode).substr(5);
                StartJoin();
            }
        }
        // Developer aid: EVO_CONSOLE="cmd;cmd" runs console commands at the start, console open.
        if (const Char *commands = std::getenv("EVO_CONSOLE"); commands != nullptr)
        {
            consoleOpen = true;
            std::string line;
            for (const Char *c = commands;; ++c)
            {
                if (*c == ';' || *c == '\0')
                {
                    if (!line.empty())
                    {
                        ConsolePrint("> " + line);
                        RunConsoleCommand(line);
                    }
                    line.clear();
                    if (*c == '\0')
                    {
                        break;
                    }
                }
                else
                {
                    line.push_back(*c);
                }
            }
        }
    }
    if (screen == Screen::MAIN_MENU)
    {
        world.HostTick(delta_seconds, MoveInput{}, FireRequest{});
    }
    else if (screen == Screen::CONNECTING)
    {
        session.Update(world, delta_seconds);
        if (session.state == net::SessionState::ACTIVE)
        {
            EnterMatch();
            banner = Banner{"CONNECTED", "Joined room " + joinAddress, {0.4f, 0.9f, 1.0f}, realTime + 3.0f};
        }
        else if (session.state == net::SessionState::FAILED)
        {
            LeaveMatch(session.failureReason);
        }
    }
    else
    {
        UpdateMatch(delta_seconds, input);
    }

    ProcessEvents();
    effects.Update(delta_seconds, world.arena);
    effects.UpdateAmbient(delta_seconds, world.arena, cameraEye);
    UpdateRenderState(delta_seconds);
    UpdateCamera(delta_seconds);
    sfx.SetListener(cameraEye, cameraYaw);
    UpdateCapture(input);

    hitMarker = std::max(0.0f, hitMarker - delta_seconds);
    damageFlash = std::max(0.0f, damageFlash - delta_seconds * 1.5f);
    for (Float &edge : hurtEdges)
    {
        edge = std::max(0.0f, edge - delta_seconds * 1.6f);
    }
    // The view punch springs back quickly.
    const Float settle = std::exp(-delta_seconds * 9.0f);
    hurtRoll *= settle;
    hurtPitch *= settle;
    shake = std::max(0.0f, shake - delta_seconds * 2.5f);
    recoil = std::max(0.0f, recoil - delta_seconds * 6.0f);
    landDip = std::max(0.0f, landDip - delta_seconds * 1.2f);
    while (!feed.empty() && realTime - feed.front().time > FEED_SECONDS)
    {
        feed.pop_front();
    }
    while (!notices.empty() && realTime - notices.front().second > 6.0f)
    {
        notices.pop_front();
    }
}

void GameScene::UpdateMatch(const Float delta_seconds, const InputFrame &input)
{
    showScoreboard = input.scoreboard || world.match.phase == MatchPhase::ENDED;
    for (const std::string &message : session.TakeMessages())
    {
        notices.emplace_back(message, realTime);
    }

    if (session.mode == net::SessionMode::CLIENT)
    {
        session.Update(world, delta_seconds);
        if (session.state == net::SessionState::FAILED)
        {
            LeaveMatch(session.failureReason);
            return;
        }
        UpdateLocalPlayerClient(delta_seconds, input);
    }
    else
    {
        UpdateLocalPlayerHost(delta_seconds, input);
        session.Update(world, delta_seconds);
    }
    PlayLocalMoveSounds();
}

void GameScene::ApplyLook(Player &player, const InputFrame &input) const
{
    if (menuOpen)
    {
        return;
    }
    const Float scale = LOOK_SCALE * options.sensitivity;
    player.yaw = math::GetWrappedAngle(player.yaw + input.lookX * scale);
    player.pitch = math::Clamp(
        player.pitch - input.lookY * scale * (options.invertY ? -1.0f : 1.0f), -MAX_PITCH, MAX_PITCH
    );
}

void GameScene::SelectWeapon(Player &player, const WeaponId weapon)
{
    const int index = static_cast<int>(weapon);
    if (!player.hasWeapon[index] || player.weapon == weapon)
    {
        return;
    }
    previousWeapon = player.weapon;
    player.weapon = weapon;
    player.fireCooldown = std::max(player.fireCooldown, 0.15f);
    sfx.Play(Sound::SWITCH, 0.6f);
}

void GameScene::HandleWeaponInput(Player &player, const InputFrame &input)
{
    if (input.selectSlot >= 0)
    {
        // Keys 1-3 pick one weapon each; 4 to 0 hold two or three and cycle through the ones you have.
        static const std::vector<WeaponId> GROUPS[7] = {
            {WeaponId::SCATTER, WeaponId::BOWLING, WeaponId::JELLY},
            {WeaponId::DUBSTEP, WeaponId::BEES, WeaponId::BUDDY},
            {WeaponId::PEEL, WeaponId::ANVIL},
            {WeaponId::CRICKET, WeaponId::POLYMORPH, WeaponId::GAZE},
            {WeaponId::GRAV, WeaponId::SINGULARITY},
            {WeaponId::SHRINK, WeaponId::FREEZE},
            {WeaponId::SWAP, WeaponId::CLUCKER}};
        if (input.selectSlot < 3)
        {
            SelectWeapon(player, static_cast<WeaponId>(input.selectSlot));
        }
        else
        {
            const std::vector<WeaponId> &group = GROUPS[input.selectSlot - 3];
            const auto here = std::find(group.begin(), group.end(), player.weapon);
            const size_t start = here == group.end() ? group.size() - 1 : static_cast<size_t>(here - group.begin());
            WeaponId choice = group[0];
            for (size_t step = 1; step <= group.size(); ++step)
            {
                const WeaponId next = group[(start + step) % group.size()];
                if (player.hasWeapon[static_cast<int>(next)])
                {
                    choice = next;
                    break;
                }
            }
            SelectWeapon(player, choice);
        }
    }
    if (input.lastWeapon)
    {
        SelectWeapon(player, previousWeapon);
    }
    if (input.cycleWeapon != 0)
    {
        int index = static_cast<int>(player.weapon);
        for (int step = 0; step < WEAPON_COUNT; ++step)
        {
            index = (index + input.cycleWeapon + WEAPON_COUNT) % WEAPON_COUNT;
            if (player.hasWeapon[index])
            {
                SelectWeapon(player, static_cast<WeaponId>(index));
                break;
            }
        }
    }
    if (input.fireHeld && fireArmed && player.alive && !player.infected &&
        player.ammo[static_cast<int>(player.weapon)] <= 0 && player.fireCooldown <= 0.0f)
    {
        // Empty: it's already reloading by itself.
        sfx.Play(Sound::EMPTY, 0.6f);
        player.fireCooldown = 0.4f;
    }
}

void GameScene::UpdateLocalPlayerHost(const Float delta_seconds, const InputFrame &input)
{
    MoveInput move;
    FireRequest fire;
    if (session.localPlayer >= 0)
    {
        Player &player = world.players[session.localPlayer];
        ApplyLook(player, input);
        if (!menuOpen)
        {
            HandleWeaponInput(player, input);
        }
        move.yaw = player.yaw;
        player.sprintHeld = !menuOpen && player.alive && input.sprint && (input.forward != 0.0f || input.right != 0.0f);
        if (!menuOpen && player.alive)
        {
            move.forward = input.forward;
            move.right = input.right;
            move.jump = input.jump;
            move.dodge = input.dodge;
            move.allowWallRun = true;
            fire.origin = World::PlayerEye(player);
            fire.direction = math::GetDirectionFromYawPitch(player.yaw, player.pitch);
            fire.throwDirection = fire.direction;
            fire.throwGrenade = input.throwGrenade;
            if (input.melee && world.CanMelee(player))
            {
                fire.melee = true;
                StartLocalSwing();
            }
            if (input.reload)
            {
                World::StartReload(player);
            }
            fire.placeMine = input.placeMine;
            if (input.fireHeld && fireArmed)
            {
                fire.fire = true;
                fire.direction = world.ApplySpread(player, fire.direction, world.random.Next());
            }
            if ((input.throwGrenade && player.grenades <= 0) || (input.placeMine && player.mines <= 0))
            {
                sfx.Play(Sound::EMPTY, 0.5f);
            }
        }
        if (!player.alive && input.firePressed && fireArmed && !menuOpen)
        {
            player.wantsRespawn = true;
        }
        if (!menuOpen && input.emote != Emote::NONE)
        {
            world.HostEmote(session.localPlayer, input.emote);
        }
    }
    world.localMoveEvents = MoveEvents{};
    world.HostTick(delta_seconds, move, fire);
}

void GameScene::UpdateLocalPlayerClient(const Float delta_seconds, const InputFrame &input)
{
    world.localMoveEvents = MoveEvents{};
    world.hazardClock += delta_seconds;
    for (HazardState &state : world.hazardStates)
    {
        state.timer += delta_seconds;
        if (state.maw == MawState::COOLDOWN && state.timer > MAW_COOLDOWN)
        {
            state.maw = MawState::IDLE;
        }
    }
    for (HazardState &state : world.hazardStates)
    {
        state.phaseTime += delta_seconds;
    }
    for (Monster &monster : world.monsters)
    {
        monster.phaseTime += delta_seconds;
        if (monster.windup > 0.0f)
        {
            monster.windup += delta_seconds;
        }
        // Rough local motion between snapshots.
        monster.move.position = monster.move.position + monster.move.velocity * delta_seconds;
    }
    for (Drop &drop : world.drops)
    {
        drop.age += delta_seconds;
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player &other = world.players[i];
        if (i == session.localPlayer || !other.active)
        {
            continue;
        }
        other.danceTimer = std::max(0.0f, other.danceTimer - delta_seconds);
        other.floatTimer = std::max(0.0f, other.floatTimer - delta_seconds);
        other.rocketTimer = std::max(0.0f, other.rocketTimer - delta_seconds);
        AdvanceFinisher(i, delta_seconds);
        other.meleeTime += delta_seconds;
        World::StepStatusTimers(other, delta_seconds);
        if (other.emote != Emote::NONE)
        {
            other.emoteTime += delta_seconds;
        }
    }
    for (Projectile &projectile : world.projectiles)
    {
        // Rough local motion between snapshots; the host corrects it 20 times a second.
        projectile.age += delta_seconds;
        if (projectile.resting)
        {
            continue;
        }
        if (projectile.kind == ProjectileKind::GRENADE || projectile.kind == ProjectileKind::MINE)
        {
            projectile.velocity.y -= 18.0f * delta_seconds;
        }
        const FVec3 motion = projectile.velocity * delta_seconds;
        const Float distance = math::GetLength(motion);
        RayHit hit;
        if (distance > 0.0f && world.arena.RayCast(projectile.position, motion * (1.0f / distance), distance, hit))
        {
            projectile.position = projectile.position + motion * (std::max(0.0f, hit.distance - 0.05f) / distance);
            projectile.velocity = FVec3{};
            continue;
        }
        projectile.position = projectile.position + motion;
    }
    if (session.localPlayer < 0)
    {
        return;
    }
    Player &player = world.players[session.localPlayer];
    player.fireCooldown = std::max(0.0f, player.fireCooldown - delta_seconds);
    player.throwCooldown = std::max(0.0f, player.throwCooldown - delta_seconds);
    player.meleeCooldown = std::max(0.0f, player.meleeCooldown - delta_seconds);
    player.meleeTime += delta_seconds;
    player.floatTimer = std::max(0.0f, player.floatTimer - delta_seconds);
    player.rocketTimer = std::max(0.0f, player.rocketTimer - delta_seconds);
    AdvanceFinisher(session.localPlayer, delta_seconds);
    World::StepStatusTimers(player, delta_seconds);
    ApplyLook(player, input);
    respawnRequestTimer = std::max(0.0f, respawnRequestTimer - delta_seconds);
    if (!player.alive)
    {
        if (input.firePressed && fireArmed && !menuOpen && respawnRequestTimer <= 0.0f)
        {
            session.SendRespawnRequest();
            respawnRequestTimer = 0.3f;
        }
        return;
    }
    if (!menuOpen)
    {
        HandleWeaponInput(player, input);
    }
    MoveInput move;
    move.yaw = player.yaw;
    player.sprintHeld = !menuOpen && input.sprint && (input.forward != 0.0f || input.right != 0.0f);
    player.danceTimer = std::max(0.0f, player.danceTimer - delta_seconds);
    if (!menuOpen)
    {
        move.forward = input.forward;
        move.right = input.right;
        move.jump = input.jump;
        move.dodge = input.dodge;
        move.allowWallRun = true;
    }
    move = world.StatusMove(player, move);
    // Emotes run locally and reach the host with the next state update.
    if (player.emote != Emote::NONE)
    {
        player.emoteTime += delta_seconds;
        if (player.emoteTime >= EmoteDuration(player.emote) || move.forward != 0.0f || move.right != 0.0f ||
            move.jump || move.dodge != DodgeDirection::NONE || (input.fireHeld && fireArmed && !menuOpen) ||
            input.throwGrenade || input.placeMine || input.melee)
        {
            player.emote = Emote::NONE;
        }
    }
    if (!menuOpen && input.emote != Emote::NONE && world.CanEmote(player))
    {
        player.emote = input.emote;
        player.emoteTime = 0.0f;
    }
    MoveEvents events;
    StepMovement(player.move, move, delta_seconds, world.arena, events);
    world.localMoveEvents = events;

    if (!menuOpen && input.reload && World::StartReload(player))
    {
        // Ours to time; the host hears about it with the next state message.
        ++session.reloadRequests;
    }
    if (!menuOpen && input.melee && world.CanMelee(player))
    {
        // Swing and lunge right away; the host decides who it kills.
        player.meleeCooldown = MELEE_COOLDOWN;
        player.emote = Emote::NONE;
        const FVec3 direction = math::GetDirectionFromYawPitch(player.yaw, player.pitch);
        FVec3 lunge = direction;
        lunge.y = 0.0f;
        if (math::GetLength(lunge) > 0.1f)
        {
            player.move.velocity = player.move.velocity + math::GetNormalized(lunge) * MELEE_LUNGE;
        }
        StartLocalSwing();
        session.SendMelee(World::PlayerEye(player), direction);
    }

    if (!menuOpen && input.fireHeld && fireArmed && world.CanFire(player))
    {
        world.ConsumeShot(player);
        const FVec3 origin = World::PlayerEye(player);
        const FVec3 direction = world.ApplySpread(
            player, math::GetDirectionFromYawPitch(player.yaw, player.pitch), world.random.Next()
        );
        const auto seed = static_cast<UInt8>(world.random.Next());
        session.SendFire(player.weapon, origin, direction, seed);
        const WeaponDef &def = GetWeaponDef(player.weapon);
        if (player.infected)
        {
            // Vomit: the host's VOMIT event draws it.
        }
        else if (player.weapon == WeaponId::DUBSTEP)
        {
            // Run the lock here too so the meter fills without waiting for the host, which decides.
            const int target = world.DubstepTarget(session.localPlayer, origin, direction);
            if (world.AdvanceLock(player, target))
            {
                player.fireCooldown = DUBSTEP_RECHARGE;
            }
            const FVec3 end = target >= 0 ? world.players[target].move.position + FVec3{0.0f, 1.1f, 0.0f}
                                          : world.Trace(origin, direction, DUBSTEP_RANGE, session.localPlayer).end;
            HandleShot(session.localPlayer, player.weapon, origin, end, seed);
        }
        else if ((def.hitscan && def.pellets <= 1) || player.weapon == WeaponId::ANVIL)
        {
            const World::TraceResult trace = world.Trace(origin, direction, 250.0f, session.localPlayer);
            HandleShot(session.localPlayer, player.weapon, origin, trace.end, seed);
        }
        else
        {
            HandleShot(session.localPlayer, player.weapon, origin, origin + direction * 10.0f, seed);
        }
        if (player.weapon == WeaponId::CRICKET)
        {
            // The kick is ours to apply: the host leaves a remote shooter's recoil to them.
            const FVec3 push = CricketRecoil(direction);
            player.move.velocity = player.move.velocity + push;
            player.move.onGround = false;
        }
    }
    if (!menuOpen && (input.throwGrenade || input.placeMine))
    {
        if (world.CanThrow(player, input.placeMine))
        {
            // Spend it locally right away so the HUD responds; the next snapshot confirms it.
            player.throwCooldown = 0.6f;
            if (input.placeMine)
            {
                player.mines = static_cast<Int16>(player.mines - 1);
            }
            else
            {
                player.grenades = static_cast<Int16>(player.grenades - 1);
            }
            session.SendThrow(input.placeMine, World::PlayerEye(player),
                              math::GetDirectionFromYawPitch(player.yaw, player.pitch));
        }
        else if (player.throwCooldown <= 0.0f)
        {
            sfx.Play(Sound::EMPTY, 0.5f);
        }
    }
}

void GameScene::PlayLocalMoveSounds()
{
    const MoveEvents &events = world.localMoveEvents;
    if (events.jumped)
    {
        sfx.Play(Sound::JUMP, 0.5f);
    }
    if (events.doubleJumped)
    {
        sfx.Play(Sound::JUMP, 0.6f);
    }
    if (events.dodged)
    {
        sfx.Play(Sound::DODGE, 0.7f);
    }
    if (events.wallRunStarted)
    {
        sfx.Play(Sound::DODGE, 0.35f);
    }
    if (events.wallJumped)
    {
        sfx.Play(Sound::JUMP, 0.65f);
    }
    if (events.launched)
    {
        sfx.Play(Sound::PAD, 0.7f);
    }
    if (events.landingSpeed > 6.0f)
    {
        sfx.Play(Sound::LAND, math::Clamp(events.landingSpeed / 18.0f, 0.2f, 0.9f));
        landDip = math::Clamp(events.landingSpeed / 60.0f, 0.0f, 0.25f);
    }
}

void GameScene::ProcessEvents()
{
    for (const GameEvent &event : world.TakeNewEvents())
    {
        HandleEvent(event);
    }
}

void GameScene::UpdateFinisherEffects(const int player_id)
{
    Player &player = world.players[player_id];
    const Float last = lastFinishTime[static_cast<size_t>(player_id)];
    const Float now = World::Finishing(player) ? player.finishTime : -1.0f;
    lastFinishTime[static_cast<size_t>(player_id)] = now;
    // Only the victim's side fires the effects, so each happens once.
    if (now < 0.0f || player.finishBy < 0 || now <= last)
    {
        return;
    }
    const Bool demo = screen != Screen::IN_MATCH;
    const auto passed = [&](const Float moment) { return last < moment && now >= moment; };
    const FVec3 at = player.renderPosition;
    const Float yaw = FinishYaw(player, player.renderYaw);
    const FVec3 forward = ForwardXZ(yaw);
    const FVec3 right = RightXZ(yaw);
    const FVec3 color = PlayerColor(player.colorIndex);
    switch (FinisherFromIndex(player.finishKind))
    {
    case FinisherId::SABER:
        if (passed(0.05f) && !demo)
        {
            sfx.PlayAt(Sound::SABER, at, 1.0f);
        }
        for (int limb = 0; limb < LIMB_COUNT; ++limb)
        {
            const Float cut = SABER_FIRST_CUT + SABER_CUT_GAP * static_cast<Float>(limb);
            if (passed(cut - 0.12f) && !demo)
            {
                sfx.PlayAt(Sound::SWING, at, 0.9f);
            }
            if (!passed(cut))
            {
                continue;
            }
            // The limb flies off, the stump glows where the blade cauterized it.
            const Float side = limb % 2 == 0 ? 1.0f : -1.0f;
            const Bool leg = limb >= 2;
            const FVec3 stump = at + right * (side * (leg ? 0.15f : 0.38f)) + FVec3{0.0f, leg ? 0.8f : 1.4f, 0.0f};
            const FVec3 fling = right * (side * 4.0f) + forward * -2.0f + FVec3{0.0f, leg ? 3.0f : 5.0f, 0.0f};
            effects.AddSeveredLimb(stump + right * (side * 0.25f) - FVec3{0.0f, leg ? 0.35f : 0.1f, 0.0f}, fling,
                                   leg ? FVec3{0.16f, 0.16f, 0.19f} : color * 0.6f, leg);
            effects.AddSparks(stump, right * side, FinisherColor(FinisherId::SABER), 14);
            effects.AddSparks(stump, {0.0f, 1.0f, 0.0f}, {1.0f, 0.85f, 0.5f}, 8);
            if (!demo)
            {
                sfx.PlayAt(Sound::SLASH, at, 1.0f);
            }
        }
        break;
    case FinisherId::RECTIFIER:
        if (passed(RECTIFIER_STAB))
        {
            effects.AddSparks(at + FVec3{0.0f, 0.9f, 0.0f} - forward * 0.3f, -forward, FinisherColor(FinisherId::RECTIFIER), 16);
            if (!demo)
            {
                sfx.PlayAt(Sound::PROBE, at, 1.0f);
                // The fuse fizz runs straight into the launch whistle.
                sfx.PlayAt(Sound::ROCKET, at, 0.9f);
            }
        }
        if (now > RECTIFIER_STAB && std::fmod(now, 0.05f) < now - last)
        {
            effects.AddSparks(at + FVec3{0.0f, 0.85f, 0.0f} - forward * 0.3f, {0.0f, 0.3f, 0.0f}, {1.0f, 0.85f, 0.35f}, 2);
        }
        break;
    case FinisherId::PUMP:
        if (passed(0.05f) && !demo)
        {
            sfx.PlayAt(Sound::SWING, at, 0.6f);
        }
        for (int stroke = 0; stroke < PUMP_STROKES; ++stroke)
        {
            // The push lands halfway through each stroke.
            if (passed(PUMP_HOSE + PUMP_STROKE * (static_cast<Float>(stroke) + 0.5f)) && !demo)
            {
                sfx.PlayAt(Sound::PUMP, at, 0.8f + 0.05f * static_cast<Float>(stroke));
            }
        }
        break;
    default:
        break;
    }
}

void GameScene::AdvanceFinisher(const int player_id, const Float delta_seconds)
{
    Player &player = world.players[player_id];
    if (!World::Finishing(player))
    {
        return;
    }
    player.finishTime += delta_seconds;
    // The host ends it with a kill or a launch; if that never arrives, let go anyway.
    if (player.finishTime > FinisherSeconds(FinisherFromIndex(player.finishKind)) + 1.0f)
    {
        ClearFinisher(player_id);
    }
}

void GameScene::ClearFinisher(const int player_id)
{
    if (player_id < 0 || player_id >= MAX_PLAYERS)
    {
        return;
    }
    Player &player = world.players[player_id];
    const int other = player.finishVictim >= 0 ? player.finishVictim : player.finishBy;
    for (const int id : {player_id, other})
    {
        if (id >= 0 && id < MAX_PLAYERS)
        {
            world.players[id].finishTime = -1.0f;
            world.players[id].finishVictim = -1;
            world.players[id].finishBy = -1;
        }
    }
}

void GameScene::StartLocalSwing()
{
    if (session.localPlayer < 0)
    {
        return;
    }
    world.players[session.localPlayer].meleeTime = 0.0f;
    sfx.Play(Sound::SWING, 0.8f);
}

void GameScene::HandleShot(
    const int shooter, const WeaponId weapon, const FVec3 &origin, const FVec3 &end, const UInt8 pellet_seed
)
{
    const Bool local = IsLocal(shooter);
    const Bool demo = screen != Screen::IN_MATCH;
    FVec3 muzzle = origin;
    if (local)
    {
        muzzle = ViewmodelMuzzle();
        recoil = weapon == WeaponId::RIFLE     ? 0.25f
                 : weapon == WeaponId::PEEL  ? 0.45f
                 : weapon == WeaponId::DUBSTEP ? 0.08f
                 : weapon == WeaponId::SCATTER ? 1.4f
                 : weapon == WeaponId::CRICKET ? 3.0f
                 : weapon == WeaponId::SINGULARITY ? 1.8f
                 : weapon == WeaponId::BOWLING ? 2.2f
                 : weapon == WeaponId::BEES    ? 0.6f
                                               : 1.0f;
        if (weapon == WeaponId::CRICKET)
        {
            shake = std::max(shake, 0.5f);
        }
    }
    else if (shooter >= 0 && shooter < MAX_PLAYERS)
    {
        Player &player = world.players[shooter];
        player.fireFlash = 0.08f;
        const FVec3 forward = math::GetDirectionFromYawPitch(player.renderYaw, player.renderPitch);
        muzzle = player.renderPosition + FVec3{0.0f, 1.3f, 0.0f} +
                 (RightXZ(player.renderYaw) * 0.28f + forward * 0.7f);
    }

    const WeaponDef &def = GetWeaponDef(weapon);
    Sound sound = Sound::RIFLE;
    if (weapon == WeaponId::RIFLE)
    {
        effects.AddBeam(muzzle, end, def.color, 0.035f, 0.07f);
        effects.AddSparks(end, math::GetNormalized(origin - end), def.color, 3);
    }
    else if (weapon == WeaponId::RAIL)
    {
        effects.AddBeam(muzzle, end, def.color, 0.16f, 0.8f);
        effects.AddBeam(muzzle, end, {1.0f, 0.9f, 1.0f}, 0.05f, 0.35f);
        effects.AddSparks(end, math::GetNormalized(origin - end), def.color, 12);
        sound = Sound::RAIL;
    }
    else if (weapon == WeaponId::SCATTER)
    {
        const FVec3 direction = math::GetNormalized(end - origin);
        for (int pellet = 0; pellet < def.pellets; ++pellet)
        {
            const FVec3 pellet_direction = PelletDirection(direction, pellet_seed, pellet, def.pelletSpread);
            const World::TraceResult trace = world.Trace(origin, pellet_direction, 250.0f, shooter);
            effects.AddBeam(muzzle, trace.end, def.color, 0.02f, 0.09f);
            if (trace.hitPlayer < 0)
            {
                effects.AddSparks(trace.end, trace.normal, def.color, 2);
            }
        }
        sound = Sound::SCATTER;
        if (local)
        {
            shake = std::max(shake, 0.18f);
        }
    }
    else if (weapon == WeaponId::DUBSTEP)
    {
        // A wobbling beam that snaps onto its target; the wub pulses rather than playing every tick.
        const FVec3 axis = end - muzzle;
        const Float length = math::GetLength(axis);
        const FVec3 direction = axis * (length > 0.0f ? 1.0f / length : 0.0f);
        const FVec3 side = math::GetNormalized(math::GetCrossProduct(direction, FVec3{0.0f, 1.0f, 0.0f}) + FVec3{0.0f, 0.001f, 0.0f});
        const FVec3 colors[] = {def.color, {1.0f, 0.25f, 0.85f}};
        for (int strand = 0; strand < 2; ++strand)
        {
            FVec3 previous = muzzle;
            constexpr int PIECES = 8;
            for (int k = 1; k <= PIECES; ++k)
            {
                const Float t = static_cast<Float>(k) / static_cast<Float>(PIECES);
                // A fat, wide wobble to match how forgiving the lock-on is.
                const Float wave = std::sin(t * 9.0f + realTime * 25.0f + static_cast<Float>(strand) * math::PI) *
                                   0.45f * std::sin(t * math::PI);
                const FVec3 point = muzzle + axis * t + side * wave + FVec3{0.0f, wave * 0.5f, 0.0f};
                effects.AddBeam(previous, point, colors[strand], 0.11f, 0.11f);
                previous = point;
            }
        }
        effects.AddSparks(end, -direction, colors[static_cast<int>(realTime * 8.0f) % 2], 1);
        const int slot = shooter >= 0 && shooter < MAX_PLAYERS ? shooter : 0;
        if (realTime - beamSoundAt[static_cast<size_t>(slot)] < 0.42f)
        {
            return;
        }
        beamSoundAt[static_cast<size_t>(slot)] = realTime;
        sound = Sound::DUBSTEP_FIRE;
    }
    else if (weapon == WeaponId::CRICKET)
    {
        sound = Sound::CRICKET;
    }
    else if (weapon == WeaponId::SHRINK)
    {
        // A pink corkscrew of rings.
        const FVec3 axis = end - muzzle;
        effects.AddBeam(muzzle, end, def.color, 0.05f, 0.25f);
        const FVec3 direction = math::GetNormalized(axis + FVec3{0.0f, 0.0001f, 0.0f});
        const FVec3 side = math::GetNormalized(math::GetCrossProduct(direction, FVec3{0.0f, 1.0f, 0.0f}) + FVec3{0.0f, 0.001f, 0.0f});
        const FVec3 lift = math::GetCrossProduct(side, direction);
        FVec3 previous = muzzle;
        constexpr int PIECES = 24;
        for (int k = 1; k <= PIECES; ++k)
        {
            const Float t = static_cast<Float>(k) / static_cast<Float>(PIECES);
            const Float angle = t * 30.0f;
            const FVec3 point = muzzle + axis * t + (side * std::cos(angle) + lift * std::sin(angle)) * 0.12f;
            effects.AddBeam(previous, point, {1.0f, 0.8f, 0.95f}, 0.025f, 0.3f);
            previous = point;
        }
        effects.AddSparks(end, -direction, def.color, 8);
        sound = Sound::SHRINK;
    }
    else if (weapon == WeaponId::SWAP)
    {
        effects.AddBeam(muzzle, end, def.color, 0.07f, 0.35f);
        effects.AddBeam(muzzle, end, {1.0f, 0.5f, 0.3f}, 0.03f, 0.35f);
        effects.AddSparks(end, math::GetNormalized(origin - end), def.color, 6);
        sound = Sound::SWAP;
    }
    else if (weapon == WeaponId::FREEZE)
    {
        effects.AddBeam(muzzle, end, def.color, 0.1f, 0.4f);
        effects.AddBeam(muzzle, end, {1.0f, 1.0f, 1.0f}, 0.03f, 0.3f);
        effects.AddSparks(end, math::GetNormalized(origin - end), {0.9f, 0.97f, 1.0f}, 14);
        sound = Sound::FREEZE;
    }
    else if (weapon == WeaponId::GRAV)
    {
        sound = Sound::GRAV_FIRE;
    }
    else if (weapon == WeaponId::SINGULARITY)
    {
        sound = Sound::NOVA_FIRE;
    }
    else if (weapon == WeaponId::CLUCKER)
    {
        sound = Sound::CLUCK_FIRE;
    }
    else if (weapon == WeaponId::PEEL)
    {
        sound = Sound::PEEL_FIRE;
    }
    else if (weapon == WeaponId::BEES)
    {
        sound = Sound::BUZZ;
    }
    else if (weapon == WeaponId::ANVIL)
    {
        // A thin targeting line and a red ring where the anvil will land.
        effects.AddBeam(muzzle, end + FVec3{0.0f, 0.05f, 0.0f}, def.color, 0.02f, 0.3f);
        effects.AddSparks(end + FVec3{0.0f, 0.1f, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.2f, 0.15f}, 10);
        sound = Sound::WHISTLE_FALL;
    }
    else if (weapon == WeaponId::POLYMORPH)
    {
        // A wobbly beam of rainbow feathers.
        const FVec3 axis = end - muzzle;
        FVec3 previous = muzzle;
        constexpr int PIECES = 16;
        for (int k = 1; k <= PIECES; ++k)
        {
            const Float t = static_cast<Float>(k) / static_cast<Float>(PIECES);
            const Float hue = t * 6.0f + realTime * 8.0f;
            const FVec3 color{0.5f + 0.5f * std::cos(hue), 0.5f + 0.5f * std::cos(hue + 2.1f), 0.5f + 0.5f * std::cos(hue + 4.2f)};
            const FVec3 point = muzzle + axis * t + FVec3{0.0f, std::sin(t * 25.0f) * 0.12f, 0.0f};
            effects.AddBeam(previous, point, color, 0.06f, 0.35f);
            previous = point;
        }
        effects.AddSparks(end, math::GetNormalized(origin - end + FVec3{0.0f, 0.001f, 0.0f}), {1.0f, 1.0f, 0.95f}, 12);
        sound = Sound::POLYMORPH;
    }
    else if (weapon == WeaponId::GAZE)
    {
        // Winding up: the eye glows and a thin red line shows where the ray will go.
        effects.AddBeam(muzzle, origin + (end - origin) * 30.0f, {1.0f, 0.2f, 0.2f}, 0.015f, 0.7f);
        effects.AddSparks(muzzle, {0.0f, 1.0f, 0.0f}, def.color, 8);
        sound = Sound::CHARGE;
    }
    else if (weapon == WeaponId::BUDDY)
    {
        sound = Sound::HISS;
    }
    else if (weapon == WeaponId::JELLY)
    {
        sound = Sound::BOING;
        if (local)
        {
            shake = std::max(shake, 0.2f);
        }
    }
    else if (weapon == WeaponId::BOWLING)
    {
        sound = Sound::BOWL;
        if (local)
        {
            shake = std::max(shake, 0.25f);
        }
    }
    else
    {
        sound = Sound::NOVA_FIRE;
    }
    effects.AddMuzzleFlash(muzzle, def.color);
    if (demo)
    {
        return;
    }
    if (local)
    {
        sfx.Play(sound, 0.7f);
    }
    else
    {
        sfx.PlayAt(sound, origin, 0.9f);
    }
}

void GameScene::HandleEvent(const GameEvent &event)
{
    const Bool demo = screen != Screen::IN_MATCH;
    const int local = session.localPlayer;
    switch (event.type)
    {
    case EventType::SHOT:
    {
        // Dubstep beams carry their target (plus one) in the top bits of c and the lock in b.
        const Bool beam = (event.c & 0x0F) == static_cast<int>(WeaponId::DUBSTEP);
        const auto weapon = beam ? WeaponId::DUBSTEP : static_cast<WeaponId>(event.c % WEAPON_COUNT);
        const int target = beam ? (event.c >> 4) - 1 : -1;
        if (weapon == WeaponId::DUBSTEP && target >= 0 && target == local && !demo)
        {
            lockWarningUntil = realTime + 0.25f;
            lockWarning = static_cast<Float>(event.b) / 255.0f;
        }
        HandleShot(event.a, weapon, event.p0, event.p1, weapon == WeaponId::DUBSTEP ? 0 : event.b);
        break;
    }
    case EventType::EXPLOSION:
    {
        const auto kind = static_cast<ProjectileKind>(event.b % static_cast<int>(ProjectileKind::COUNT));
        const BlastDef &blast = GetBlastDef(kind);
        const Bool drop = kind == ProjectileKind::BASS;
        const Float scale = blast.radius / GetBlastDef(ProjectileKind::NOVA).radius;
        FVec3 color{1.0f, 0.55f, 0.15f};
        if (kind == ProjectileKind::BASS)
        {
            color = {0.35f, 1.0f, 0.55f};
        }
        else if (kind == ProjectileKind::GRAV)
        {
            if (event.c == 1)
            {
                // Someone slammed into the floor after floating.
                effects.AddExplosion(event.p0, {0.6f, 0.5f, 0.45f}, 0.45f);
                effects.AddSparks(event.p0, {0.0f, 1.0f, 0.0f}, {0.8f, 0.7f, 0.6f}, 20);
                if (!demo)
                {
                    sfx.PlayAt(Sound::SLAM, event.p0, 1.0f);
                    const Float distance = math::GetLength(event.p0 - cameraEye);
                    shake = std::max(shake, math::Clamp(1.0f - distance / 10.0f, 0.0f, 1.0f) * 0.5f);
                }
                break;
            }
            // A soft lavender pop: the field, not a fireball.
            const FVec3 grav = GetWeaponDef(WeaponId::GRAV).color;
            effects.AddExplosion(event.p0, grav, 0.6f);
            for (int k = 0; k < 6; ++k)
            {
                const Float angle = static_cast<Float>(k) * 1.047f;
                effects.AddSparks(event.p0, {std::sin(angle), 0.8f, std::cos(angle)}, grav, 6);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::FLOAT_UP, event.p0, 1.0f);
            }
            break;
        }
        else if (kind == ProjectileKind::SINGULARITY)
        {
            color = {0.5f, 0.45f, 1.0f};
            effects.AddExplosion(event.p0, {0.1f, 0.1f, 0.2f}, scale * 0.8f);
        }
        else if (kind == ProjectileKind::CHICKEN)
        {
            // Feathers everywhere.
            for (int k = 0; k < 5; ++k)
            {
                const Float angle = static_cast<Float>(k) * 1.256f;
                effects.AddSparks(event.p0, {std::sin(angle), 0.9f, std::cos(angle)}, {1.0f, 1.0f, 0.95f}, 10);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::CLUCK, event.p0, 0.9f);
            }
        }
        else if (kind == ProjectileKind::METEOR)
        {
            // A molten crater.
            color = PowerColor(PowerKind::METEOR);
            effects.AddExplosion(event.p0, {1.0f, 0.85f, 0.4f}, scale * 0.6f);
            for (int k = 0; k < 10; ++k)
            {
                const Float angle = static_cast<Float>(k) * 0.628f;
                effects.AddSparks(event.p0, {std::sin(angle), 0.35f, std::cos(angle)}, {1.0f, 0.45f, 0.1f}, 10);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::THUMP, event.p0, 1.0f);
            }
        }
        else if (kind == ProjectileKind::ANVIL)
        {
            color = {0.8f, 0.75f, 0.7f};
            effects.AddSparks(event.p0, {0.0f, 1.0f, 0.0f}, {1.0f, 0.9f, 0.6f}, 24);
            if (!demo)
            {
                sfx.PlayAt(Sound::ANVIL, event.p0, 1.0f);
            }
        }
        else if (kind == ProjectileKind::JELLY)
        {
            // A crushing jelly landing.
            color = {0.4f, 1.0f, 0.35f};
            for (int k = 0; k < 10; ++k)
            {
                const Float angle = static_cast<Float>(k) * 0.628f;
                effects.AddSparks(event.p0 + FVec3{0.0f, 0.2f, 0.0f}, {std::sin(angle), 0.4f, std::cos(angle)}, color, 6);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::THUMP, event.p0, 1.0f);
                sfx.PlayAt(Sound::SQUISH, event.p0, 0.7f);
            }
        }
        else if (kind == ProjectileKind::BUDDY || kind == ProjectileKind::BOOMER)
        {
            color = {1.0f, 0.35f, 0.08f};
            effects.AddExplosion(event.p0 + FVec3{0.0f, 0.6f, 0.0f}, {1.0f, 0.85f, 0.3f}, scale * 0.6f);
        }
        else if (kind == ProjectileKind::CRICKET)
        {
            // A white-blue shockwave much bigger than the pellet that made it.
            color = {0.7f, 0.85f, 1.0f};
            effects.AddExplosion(event.p0, {1.0f, 1.0f, 1.0f}, scale * 0.5f);
        }
        if (drop)
        {
            // The bass drops: a rainbow burst of light and confetti sparks.
            const FVec3 colors[] = {{1.0f, 0.2f, 0.8f}, {0.2f, 0.9f, 1.0f}, {0.6f, 1.0f, 0.2f}, {1.0f, 0.8f, 0.1f}};
            for (int k = 0; k < 4; ++k)
            {
                const Float angle = static_cast<Float>(k) * math::PI * 0.5f;
                effects.AddExplosion(event.p0 + FVec3{std::sin(angle) * 0.6f, 0.3f * static_cast<Float>(k % 2), std::cos(angle) * 0.6f},
                                     colors[k], scale * 0.7f);
                effects.AddSparks(event.p0, {std::sin(angle), 0.7f, std::cos(angle)}, colors[k], 14);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::DROP, event.p0, 1.0f);
            }
        }
        else if (kind == ProjectileKind::MINE)
        {
            color = {1.0f, 0.3f, 0.12f};
        }
        effects.AddExplosion(event.p0, color, scale);
        // Burn mark on the floor or wall the blast went off against.
        const FVec3 probes[] = {{0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}};
        for (const FVec3 &probe : probes)
        {
            RayHit hit;
            if (world.arena.RayCast(event.p0, probe, 1.2f, hit))
            {
                effects.AddScorch(event.p0 + probe * hit.distance + hit.normal * 0.02f, hit.normal,
                                  1.6f * scale);
                break;
            }
        }
        if (!demo)
        {
            sfx.PlayAt(Sound::EXPLOSION, event.p0, kind == ProjectileKind::MINE ? 1.0f : 0.9f);
            const Float distance = math::GetLength(event.p0 - cameraEye);
            shake = std::max(shake, math::Clamp(1.0f - distance / (12.0f * scale), 0.0f, 1.0f) * 0.6f * scale);
        }
        break;
    }
    case EventType::THROW:
        if (!demo)
        {
            if (event.a == local && local >= 0)
            {
                sfx.Play(Sound::THROW, 0.7f);
                recoil = std::max(recoil, 0.6f);
            }
            else
            {
                sfx.PlayAt(Sound::THROW, event.p0, 0.6f);
            }
        }
        break;
    case EventType::BOUNCE:
    {
        const auto kind = static_cast<ProjectileKind>(event.b % static_cast<int>(ProjectileKind::COUNT));
        if (kind == ProjectileKind::VOMIT)
        {
            effects.AddSparks(event.p0, event.p1, {0.5f, 0.85f, 0.15f}, 26);
            effects.AddScorch(event.p0, event.p1, 1.6f);
            if (!demo)
            {
                sfx.PlayAt(Sound::SQUISH, event.p0, 0.6f);
            }
            break;
        }
        if (kind == ProjectileKind::PEEL)
        {
            effects.AddSparks(event.p0, event.p1, GetWeaponDef(WeaponId::PEEL).color, 4);
            if (!demo)
            {
                sfx.PlayAt(Sound::SQUISH, event.p0, event.c == 2 ? 0.35f : 0.25f);
            }
            break;
        }
        if (kind == ProjectileKind::BUDDY)
        {
            // Fuse lit.
            if (!demo)
            {
                sfx.PlayAt(Sound::HISS, event.p0, 1.0f);
            }
            break;
        }
        if (kind == ProjectileKind::BOWLING)
        {
            if (event.c == 2)
            {
                // STRIKE!
                effects.AddSparks(event.p0 + FVec3{0.0f, 0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 18);
                effects.AddSparks(event.p0 + FVec3{0.0f, 0.5f, 0.0f}, event.p1, {1.0f, 0.2f, 0.2f}, 12);
            }
            if (!demo)
            {
                sfx.PlayAt(event.c == 2 ? Sound::STRIKE : event.c == 1 ? Sound::POOF : Sound::BOUNCE, event.p0,
                           event.c == 2 ? 1.0f : 0.7f);
            }
            break;
        }
        if (kind == ProjectileKind::SINGULARITY)
        {
            // The black hole tears open.
            effects.AddExplosion(event.p0, GetWeaponDef(WeaponId::SINGULARITY).color, 0.5f);
            if (!demo)
            {
                sfx.PlayAt(Sound::SINGULARITY, event.p0, 1.0f);
            }
            break;
        }
        if (!demo)
        {
            sfx.PlayAt(kind == ProjectileKind::PEEL ? Sound::RICOCHET : Sound::BOUNCE, event.p0, 0.6f);
        }
        break;
    }
    case EventType::HAZARD:
    {
        const auto action = static_cast<HazardAction>(event.b);
        const Bool client = session.mode == net::SessionMode::CLIENT;
        if (client && event.c < world.hazardStates.size())
        {
            HazardState &state = world.hazardStates[event.c];
            if (action == HazardAction::MAW_WINDUP && state.maw != MawState::WINDUP)
            {
                state.maw = MawState::WINDUP;
                state.timer = 0.0f;
            }
            else if (action == HazardAction::MAW_BITE && state.maw != MawState::COOLDOWN)
            {
                state.maw = MawState::COOLDOWN;
                state.timer = 0.0f;
            }
        }
        if (action == HazardAction::LAVA_BURN)
        {
            effects.AddSparks(event.p0 + FVec3{0.0f, 0.3f, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.5f, 0.1f}, 4);
        }
        else if (action == HazardAction::MAW_BITE && event.a != 255)
        {
            effects.AddBloodHit(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, event.p0, 120);
        }
        if (demo)
        {
            break;
        }
        switch (action)
        {
        case HazardAction::SPIKES_FIRE:
            sfx.PlayAt(Sound::SPIKES, event.p0, 0.8f);
            break;
        case HazardAction::MAW_WINDUP:
            sfx.PlayAt(Sound::GROWL, event.p0, 1.0f);
            break;
        case HazardAction::MAW_BITE:
            sfx.PlayAt(Sound::CHOMP, event.p0, 1.0f);
            break;
        case HazardAction::LAVA_BURN:
            sfx.PlayAt(Sound::SIZZLE, event.p0, event.a == local ? 0.7f : 0.4f);
            break;
        }
        break;
    }
    case EventType::EMOTE:
    {
        static constexpr Sound EMOTE_SOUNDS[EMOTE_COUNT] = {Sound::EMPTY,   Sound::DISCO,   Sound::CLUCK, Sound::AIRHORN,
                                                            Sound::LAUGH,   Sound::WHISTLE, Sound::TROMBONE};
        const int emote = event.b % EMOTE_COUNT;
        if (demo || emote == 0 || event.a >= MAX_PLAYERS)
        {
            break;
        }
        if (event.a == local)
        {
            sfx.Play(EMOTE_SOUNDS[emote], 0.8f);
        }
        else
        {
            sfx.PlayAt(EMOTE_SOUNDS[emote], world.players[event.a].move.position, 0.9f);
        }
        break;
    }
    case EventType::DANCE:
    {
        const int victim = event.a % MAX_PLAYERS;
        const int attacker = event.b == 255 ? -1 : event.b;
        // Clients learn about the dance here before the next snapshot confirms it.
        world.players[victim].danceTimer = std::max(world.players[victim].danceTimer, DANCE_SECONDS - 0.1f);
        world.players[victim].emote = Emote::NONE;
        if (demo)
        {
            break;
        }
        if (victim == local)
        {
            sfx.Play(Sound::WUB, 0.9f);
            banner = Banner{"YOU'VE BEEN WUBBED", "Dance! ...the drop is coming", {0.4f, 1.0f, 0.6f}, realTime + DANCE_SECONDS};
        }
        else
        {
            sfx.PlayAt(Sound::WUB, event.p0, 1.0f);
            if (attacker == local && local >= 0)
            {
                banner = Banner{"WUBBED " + PlayerName(victim), "Wait for the drop...", {0.4f, 1.0f, 0.6f},
                                realTime + DANCE_SECONDS};
            }
        }
        break;
    }
    case EventType::MELEE:
    {
        const int attacker = event.a % MAX_PLAYERS;
        if (attacker == local && local >= 0)
        {
            // Already swung locally.
            break;
        }
        world.players[attacker].meleeTime = 0.0f;
        if (!demo)
        {
            sfx.PlayAt(Sound::SWING, event.p0, 0.8f);
        }
        break;
    }
    case EventType::FINISH:
    {
        const int attacker = event.a % MAX_PLAYERS;
        if (event.b == 255)
        {
            ClearFinisher(attacker);
            break;
        }
        const int victim = event.b % MAX_PLAYERS;
        const auto kind = FinisherFromIndex(event.c);
        // Clients learn about the finisher here; the host already set it up.
        Player &a = world.players[attacker];
        Player &v = world.players[victim];
        for (Player *player : {&a, &v})
        {
            player->finishTime = std::max(player->finishTime, 0.0f);
            player->finishKind = static_cast<UInt8>(kind);
            player->emote = Emote::NONE;
            player->danceTimer = 0.0f;
            player->floatTimer = 0.0f;
            player->freezeTimer = 0.0f;
            player->slipTimer = 0.0f;
            player->chickenTimer = 0.0f;
            player->meleeTime = 10.0f;
            if (IsLocal(static_cast<int>(player - world.players.data())))
            {
                // Our lunge stops dead.
                player->move.velocity.x = 0.0f;
                player->move.velocity.z = 0.0f;
            }
        }
        a.finishVictim = static_cast<Int8>(victim);
        a.finishBy = -1;
        v.finishBy = static_cast<Int8>(attacker);
        v.finishVictim = -1;
        lastFinishTime[static_cast<size_t>(attacker)] = 0.0f;
        lastFinishTime[static_cast<size_t>(victim)] = 0.0f;
        if ((IsLocal(attacker) || IsLocal(victim)) && !demo)
        {
            // Watch from the side.
            const FVec3 across = event.p1 - event.p0;
            orbitAngle = std::atan2(across.x, across.z) + math::PI * 0.5f;
        }
        if (demo)
        {
            break;
        }
        const FVec3 tint = FinisherColor(kind);
        if (victim == local && local >= 0)
        {
            const Char *how = kind == FinisherId::RECTIFIER ? "Something is very wrong back there"
                              : kind == FinisherId::PUMP    ? "Open wide..."
                                                            : "This is going to sting";
            banner = Banner{PlayerName(attacker) + " got you", how, tint, realTime + FinisherSeconds(kind)};
        }
        else if (attacker == local && local >= 0)
        {
            banner = Banner{std::string("FINISHER: ") + FinisherName(kind), "You can't be hurt until it's done", tint,
                            realTime + FinisherSeconds(kind)};
        }
        break;
    }
    case EventType::STATUS:
    {
        const int victim = event.a % MAX_PLAYERS;
        const int attacker = event.b == 255 ? -1 : event.b;
        const auto kind = static_cast<StatusKind>(event.c);
        Player &player = world.players[victim];
        const Bool client = session.mode == net::SessionMode::CLIENT;
        Sound sound = Sound::EMPTY;
        const Char *title = nullptr;
        const Char *subtitle = "";
        FVec3 tint{1.0f, 1.0f, 1.0f};
        switch (kind)
        {
        case StatusKind::FLOAT:
            player.floatTimer = std::max(player.floatTimer, FLOAT_SECONDS - 0.1f);
            player.emote = Emote::NONE;
            title = "ZERO G";
            subtitle = "What goes up...";
            tint = GetWeaponDef(WeaponId::GRAV).color;
            break;
        case StatusKind::SHRINK:
            player.shrinkTimer = std::max(player.shrinkTimer, SHRINK_SECONDS - 0.1f);
            sound = Sound::SHRINK;
            title = "SHRUNK!";
            subtitle = "Don't get stepped on";
            tint = GetWeaponDef(WeaponId::SHRINK).color;
            effects.AddSparks(event.p0 + FVec3{0.0f, 0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}, tint, 16);
            break;
        case StatusKind::FREEZE:
            player.freezeTimer = std::max(player.freezeTimer, FREEZE_SECONDS - 0.1f);
            player.emote = Emote::NONE;
            title = "FROZEN SOLID";
            subtitle = "One good hit and you shatter";
            tint = GetWeaponDef(WeaponId::FREEZE).color;
            effects.AddSparks(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.9f, 0.97f, 1.0f}, 20);
            break;
        case StatusKind::CHICKEN:
            player.chickenTimer = std::max(player.chickenTimer, CHICKEN_SECONDS - 0.1f);
            player.emote = Emote::NONE;
            sound = Sound::POLYMORPH;
            title = "BAWK BAWK!";
            subtitle = "You're a chicken. Run!";
            tint = GetWeaponDef(WeaponId::POLYMORPH).color;
            effects.AddExplosion(event.p0 + FVec3{0.0f, 0.8f, 0.0f}, {1.0f, 1.0f, 0.95f}, 0.4f);
            for (int k = 0; k < 6; ++k)
            {
                const Float angle = static_cast<Float>(k) * 1.047f;
                effects.AddSparks(event.p0 + FVec3{0.0f, 0.8f, 0.0f}, {std::sin(angle), 0.8f, std::cos(angle)},
                                  {1.0f, 1.0f, 0.95f}, 8);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::CLUCK, event.p0, 1.0f);
            }
            break;
        case StatusKind::ROCKET:
            // The Rectifier finisher is over: lift-off.
            ClearFinisher(victim);
            player.rocketTimer = std::max(player.rocketTimer, ROCKET_SECONDS - 0.1f);
            player.rocketBy = static_cast<Int8>(attacker);
            player.emote = Emote::NONE;
            player.floatTimer = 0.0f;
            player.chickenTimer = 0.0f;
            title = "RECTIFIED!";
            subtitle = "You're going out with a bang";
            tint = FinisherColor(FinisherId::RECTIFIER);
            effects.AddSparks(event.p0 + FVec3{0.0f, 0.9f, 0.0f}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.8f, 0.3f}, 18);
            break;
        case StatusKind::SLAM:
            player.floatTimer = 0.0f;
            if (client && victim == local && local >= 0)
            {
                // The host leaves our own slam to us.
                player.move.velocity.y = -SLAM_SPEED;
                player.move.velocity.x = 0.0f;
                player.move.velocity.z = 0.0f;
                player.move.onGround = false;
            }
            break;
        }
        if (demo)
        {
            break;
        }
        if (sound != Sound::EMPTY)
        {
            sfx.PlayAt(sound, event.p0, 0.9f);
        }
        if (title != nullptr && victim == local && local >= 0)
        {
            banner = Banner{title, subtitle, tint, realTime + 1.8f};
        }
        else if (title != nullptr && attacker == local && local >= 0 && kind == StatusKind::ROCKET)
        {
            banner = Banner{"RECTIFIED " + PlayerName(victim), "Enjoy the show", tint, realTime + 1.8f};
        }
        else if (title != nullptr && attacker == local && local >= 0 && kind == StatusKind::CHICKEN)
        {
            banner = Banner{"CHICKENED " + PlayerName(victim), "One hit and they're nuggets", tint, realTime + 1.5f};
        }
        else if (title != nullptr && attacker == local && local >= 0 && kind != StatusKind::FLOAT)
        {
            banner = Banner{std::string(title) == "SHRUNK!" ? "SHRANK " + PlayerName(victim) : "FROZE " + PlayerName(victim),
                            kind == StatusKind::FREEZE ? "Now hit them!" : "Go step on them!", tint, realTime + 1.5f};
        }
        break;
    }
    case EventType::SWAP:
    {
        const FVec3 color = GetWeaponDef(WeaponId::SWAP).color;
        effects.AddSpawnColumn(event.p0, color);
        effects.AddSpawnColumn(event.p1, color);
        effects.AddBeam(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, event.p1 + FVec3{0.0f, 1.0f, 0.0f}, color, 0.05f, 0.5f);
        if (!demo)
        {
            sfx.PlayAt(Sound::TELEPORT, event.p0, 0.9f);
            sfx.PlayAt(Sound::TELEPORT, event.p1, 0.9f);
            if ((event.a == local || event.b == local) && local >= 0)
            {
                banner = Banner{"SWITCHEROO!", event.a == local ? "Swapped with " + PlayerName(event.b)
                                                                : "Swapped with " + PlayerName(event.a),
                                color, realTime + 1.5f};
            }
        }
        break;
    }
    case EventType::MINE_ARMED:
        if (!demo)
        {
            sfx.PlayAt(Sound::MINE_ARM, event.p0, event.a == local ? 0.6f : 0.4f);
        }
        break;
    case EventType::KILL:
    {
        const int killer = event.a == 255 ? -1 : event.a;
        const int victim = event.b;
        const auto weapon =
            static_cast<DamageSource>((event.c & 0x7F) % static_cast<int>(DamageSource::COUNT));
        const Bool headshot = (event.c & 0x80) != 0;
        const FVec3 color = victim < MAX_PLAYERS ? PlayerColor(world.players[victim].colorIndex) : FVec3{1, 1, 1};
        if (victim < MAX_PLAYERS)
        {
            ClearFinisher(victim);
        }
        // A point-blank Scattergun blast tears a player apart like an explosion does.
        if (weapon == DamageSource::RECTIFIER)
        {
            // Off like a firework: a bang, shells of colored stars, and a few bits raining down.
            effects.AddFireworks(event.p0 + FVec3{0.0f, 0.9f, 0.0f});
            effects.AddGibs(event.p0, FVec3{0.0f, 4.0f, 0.0f}, color, false, true);
            if (!demo)
            {
                sfx.PlayAt(Sound::FIREWORKS, event.p0, 1.0f);
                const Float distance = math::GetLength(event.p0 - cameraEye);
                shake = std::max(shake, math::Clamp(1.0f - distance / 25.0f, 0.0f, 1.0f) * 0.35f);
            }
        }
        else if (weapon == DamageSource::PUMP)
        {
            // Pumped until they popped: a wet bang and bits everywhere.
            effects.AddExplosion(event.p0 + FVec3{0.0f, 1.4f, 0.0f}, FinisherColor(FinisherId::PUMP), 0.6f);
            effects.AddGibs(event.p0 + FVec3{0.0f, 0.4f, 0.0f}, FVec3{0.0f, 3.0f, 0.0f}, color, false, true);
            if (!demo)
            {
                sfx.PlayAt(Sound::POP, event.p0, 1.0f);
                const Float distance = math::GetLength(event.p0 - cameraEye);
                shake = std::max(shake, math::Clamp(1.0f - distance / 15.0f, 0.0f, 1.0f) * 0.4f);
            }
        }
        else if (weapon == DamageSource::SHATTER)
        {
            // Bursts into ice: chunks of the body plus a spray of frosty shards.
            effects.AddGibs(event.p0, event.p1, {0.7f, 0.9f, 1.0f}, false, true);
            for (int k = 0; k < 6; ++k)
            {
                const Float angle = static_cast<Float>(k) * 1.047f;
                effects.AddSparks(event.p0 + FVec3{0.0f, 1.0f, 0.0f}, {std::sin(angle), 0.6f, std::cos(angle)},
                                  {0.85f, 0.95f, 1.0f}, 12);
            }
            if (!demo)
            {
                sfx.PlayAt(Sound::SHATTER, event.p0, 1.0f);
            }
        }
        else
        {
            effects.AddGibs(event.p0, event.p1, color, headshot,
                            IsExplosive(weapon) || weapon == DamageSource::SCATTER || weapon == DamageSource::MAW ||
                                weapon == DamageSource::SPIKES || weapon == DamageSource::SQUASH ||
                                weapon == DamageSource::GAZER || weapon == DamageSource::LASER ||
                                weapon == DamageSource::POLYMORPH || weapon == DamageSource::GAZE);
            if (weapon == DamageSource::POLYMORPH)
            {
                // Nuggets and feathers.
                for (int k = 0; k < 5; ++k)
                {
                    const Float angle = static_cast<Float>(k) * 1.256f;
                    effects.AddSparks(event.p0 + FVec3{0.0f, 0.6f, 0.0f}, {std::sin(angle), 0.9f, std::cos(angle)},
                                      {1.0f, 1.0f, 0.95f}, 10);
                }
                if (!demo)
                {
                    sfx.PlayAt(Sound::CLUCK, event.p0, 1.0f);
                }
            }
        }
        if (!demo && weapon == DamageSource::SQUASH)
        {
            sfx.PlayAt(Sound::SQUISH, event.p0, 1.0f);
        }
        if (!demo && weapon == DamageSource::MELEE)
        {
            sfx.PlayAt(Sound::SLASH, event.p0, 1.0f);
        }
        if (victim < MAX_PLAYERS)
        {
            world.players[victim].alive = false;
        }
        if (demo)
        {
            break;
        }
        sfx.PlayAt(Sound::DEATH, event.p0, 0.9f);
        FeedEntry entry;
        entry.killer = killer;
        entry.victim = victim;
        entry.killerName = PlayerName(killer);
        entry.victimName = PlayerName(victim);
        entry.killerColor = killer >= 0 ? PlayerColor(world.players[killer].colorIndex) : FVec3{1, 1, 1};
        entry.victimColor = color;
        entry.weapon = weapon;
        entry.headshot = headshot;
        entry.time = realTime;
        feed.push_back(entry);
        while (feed.size() > 6)
        {
            feed.pop_front();
        }
        if (victim == local && local >= 0)
        {
            deathPosition = event.p0;
            deathYaw = cameraYaw;
            deathStartTime = realTime;
            std::string by = killer == victim ? "You fragged yourself" : "Fragged by " + PlayerName(killer);
            if (killer == victim && weapon == DamageSource::LAVA)
            {
                by = "You burned in the lava";
            }
            else if (killer == victim && weapon == DamageSource::SPIKES)
            {
                by = "Impaled on the spikes";
            }
            else if (killer == victim && weapon == DamageSource::MAW)
            {
                by = "The Maw ate you";
            }
            else if (killer == victim && weapon == DamageSource::GAZER)
            {
                by = "Disintegrated by a Gazer";
            }
            else if (killer == victim && weapon == DamageSource::BOOMER)
            {
                by = "A Boomer blew you up";
            }
            else if (killer == victim && weapon == DamageSource::THUMPER)
            {
                by = "Flattened by a Thumper";
            }
            else if (weapon == DamageSource::MAW && killer >= 0 && killer < MAX_PLAYERS &&
                     world.players[killer].power == PowerKind::MAW)
            {
                by = PlayerName(killer) + " became the Maw and ate you";
            }
            else if (IsHazard(weapon))
            {
                const Char *what = weapon == DamageSource::MAW       ? "Maw"
                                   : weapon == DamageSource::LAVA    ? "lava"
                                   : weapon == DamageSource::SPIKES  ? "spikes"
                                   : weapon == DamageSource::GAZER   ? "Gazer"
                                   : weapon == DamageSource::BOOMER  ? "Boomers"
                                                                     : "Thumper";
                by = PlayerName(killer) + " fed you to the " + what;
            }
            else if (weapon == DamageSource::STOMP)
            {
                by = PlayerName(killer) + " stomped you flat";
            }
            else if (weapon == DamageSource::RAMPAGE)
            {
                by = PlayerName(killer) + " ran you over";
            }
            else if (weapon == DamageSource::DEVOUR)
            {
                by = PlayerName(killer) + " ate you whole";
            }
            else if (weapon == DamageSource::LASER)
            {
                by = PlayerName(killer) + " lasered you with their eyes";
            }
            else if (weapon == DamageSource::PEEL)
            {
                by = killer == victim ? "You slipped on your own banana peel"
                                      : PlayerName(killer) + "'s banana peel was the end of you";
            }
            else if (weapon == DamageSource::ANVIL)
            {
                by = killer == victim ? "You dropped an anvil on yourself" : PlayerName(killer) + " dropped an anvil on you";
            }
            else if (weapon == DamageSource::BOWLING)
            {
                by = "STRIKE! " + PlayerName(killer) + " bowled you over";
            }
            else if (weapon == DamageSource::GAZE)
            {
                by = PlayerName(killer) + " disintegrated you with a Gazer's eye";
            }
            else if (weapon == DamageSource::JELLY)
            {
                by = PlayerName(killer) + "'s jelly flattened you";
            }
            else if (weapon == DamageSource::BUDDY)
            {
                by = PlayerName(killer) + "'s little Boomer got you";
            }
            else if (weapon == DamageSource::POLYMORPH)
            {
                by = PlayerName(killer) + " turned you into nuggets";
            }
            else if (weapon == DamageSource::DUBSTEP)
            {
                by = killer == victim ? "You dropped the bass on yourself" : PlayerName(killer) + " dropped the bass on you";
            }
            else if (weapon == DamageSource::RECTIFIER)
            {
                by = killer == victim ? "You went off like a firework" : PlayerName(killer) + " rectified you. Pretty!";
            }
            else if (weapon == DamageSource::PUMP)
            {
                by = PlayerName(killer) + " pumped you up until you popped";
            }
            else if (weapon == DamageSource::MELEE)
            {
                by = PlayerName(killer) + " sliced you to pieces";
            }
            banner = Banner{by, "", {1.0f, 0.3f, 0.25f}, realTime + 3.0f};
        }
        else if (killer == local && local >= 0)
        {
            sfx.Play(Sound::FRAG, 0.7f);
            if (weapon == DamageSource::DUBSTEP)
            {
                banner = Banner{"You dropped the bass on " + PlayerName(victim), "WUB WUB WUB", {0.4f, 1.0f, 0.6f},
                                realTime + 2.0f};
            }
            else if (weapon == DamageSource::RECTIFIER)
            {
                banner = Banner{"You rectified " + PlayerName(victim), "Ooooh, aaaah", FinisherColor(FinisherId::RECTIFIER),
                                realTime + 2.0f};
            }
            else if (weapon == DamageSource::PUMP)
            {
                banner = Banner{"You popped " + PlayerName(victim), "POP!", FinisherColor(FinisherId::PUMP), realTime + 2.0f};
            }
            else if (weapon == DamageSource::MELEE)
            {
                banner = Banner{"You sliced " + PlayerName(victim) + " to pieces", "", FinisherColor(FinisherId::SABER),
                                realTime + 2.0f};
            }
            else
            {
                banner = Banner{"You fragged " + PlayerName(victim), headshot ? "HEADSHOT" : "",
                                {1.0f, 0.85f, 0.3f}, realTime + 2.0f};
            }
        }
        break;
    }
    case EventType::HIT:
    {
        const int attacker = event.a == 255 ? -1 : event.a;
        if (!(event.b == local && local >= 0 && !demo))
        {
            effects.AddBloodHit(event.p0, event.p1, event.c);
        }
        if (demo)
        {
            break;
        }
        if (attacker == local && event.b != local && local >= 0)
        {
            hitMarker = 0.22f;
            sfx.Play(Sound::HIT, 0.5f);
        }
        if (event.b == local && local >= 0)
        {
            const Float amount = static_cast<Float>(event.c);
            const Float strength = math::Clamp(amount / 40.0f, 0.35f, 1.0f);
            damageFlash = std::min(1.0f, damageFlash + amount / 60.0f);
            // Light up the screen edge facing whoever did it; falls and self-damage come from below.
            FVec3 from = event.p1 - event.p0;
            from.y = 0.0f;
            Float side = 0.0f;
            if (LengthXZ(from) > 0.3f)
            {
                from = math::GetNormalized(from);
                const Float ahead = math::GetDotProduct(from, ForwardXZ(cameraYaw));
                side = math::GetDotProduct(from, RightXZ(cameraYaw));
                hurtEdges[0] = std::max(hurtEdges[0], strength * std::max(0.0f, ahead));
                hurtEdges[1] = std::max(hurtEdges[1], strength * std::max(0.0f, -ahead));
                hurtEdges[2] = std::max(hurtEdges[2], strength * std::max(0.0f, -side));
                hurtEdges[3] = std::max(hurtEdges[3], strength * std::max(0.0f, side));
            }
            else
            {
                hurtEdges[1] = std::max(hurtEdges[1], strength);
            }
            hurtRoll = math::Clamp(hurtRoll - side * 0.09f * strength, -0.12f, 0.12f);
            hurtPitch = std::min(hurtPitch + 0.035f * strength, 0.08f);
            shake = std::max(shake, 0.12f + 0.2f * strength);
            sfx.Play(Sound::HURT, 0.55f + 0.35f * strength);
        }
        break;
    }
    case EventType::PICKUP:
    {
        const auto kind = static_cast<PickupKind>(event.b);
        effects.AddPickupBurst(event.p0, PickupColor(kind));
        if (demo)
        {
            break;
        }
        if (event.a == local && local >= 0)
        {
            sfx.Play(PickupSound(kind), 0.75f);
            pickupBanner = Banner{std::string("+ ") + PickupName(kind), "", PickupColor(kind), realTime + 2.0f};
            if (IsPowerPickup(kind))
            {
                banner = Banner{PowerName(PowerOf(kind)), PowerHint(PowerOf(kind)), PowerColor(PowerOf(kind)), realTime + 3.0f};
                shake = std::max(shake, 0.3f);
            }
        }
        else
        {
            sfx.PlayAt(PickupSound(kind), event.p0, 0.4f);
        }
        break;
    }
    case EventType::SPAWN:
    {
        const FVec3 color = event.a < MAX_PLAYERS ? PlayerColor(world.players[event.a].colorIndex) : FVec3{1, 1, 1};
        effects.AddSpawnColumn(event.p0, color);
        if (event.a < MAX_PLAYERS)
        {
            world.players[event.a].renderPosition = event.p0;
        }
        if (!demo)
        {
            sfx.PlayAt(Sound::SPAWN, event.p0, event.a == local ? 0.8f : 0.5f);
        }
        break;
    }
    case EventType::MONSTER:
    case EventType::LASER:
    case EventType::POWER:
    case EventType::DROP:
    case EventType::RELEASE:
    case EventType::CONTACT:
    case EventType::SLIP:
    case EventType::INFECT:
    case EventType::ROUND:
    case EventType::VOMIT:
        HandleChaosEvent(event);
        break;
    case EventType::MATCH_END:
        if (!demo)
        {
            sfx.Play(Sound::MATCH_END, 0.8f);
            const int winner = event.a == 255 ? -1 : event.a;
            banner = Banner{winner == local ? "YOU WIN THE MATCH" : PlayerName(winner) + " wins the match",
                            "Next match starts shortly", {1.0f, 0.8f, 0.2f}, realTime + 8.0f};
            if (world.InfectedMode())
            {
                const std::string mvp = winner >= 0 ? "MVP: " + PlayerName(winner) + "  -  " : std::string();
                banner = world.match.survivorsWon
                             ? Banner{"THE SURVIVORS HELD OUT", mvp + "Next round starts shortly", {1.0f, 0.82f, 0.4f},
                                      realTime + 8.0f}
                             : Banner{"EVERYONE WAS INFECTED", mvp + "Next round starts shortly", {0.45f, 1.0f, 0.3f},
                                      realTime + 8.0f};
            }
        }
        break;
    case EventType::MATCH_START:
        if (!demo)
        {
            feed.clear();
            banner = Banner{"FIGHT", "First to " + std::to_string(world.settings.fragLimit) + " frags",
                            {1.0f, 0.6f, 0.2f}, realTime + 2.5f};
            if (world.InfectedMode())
            {
                for (Player &p : world.players)
                {
                    p.infected = false;
                }
                banner = Banner{"INFECTED", "Someone is about to turn. Survive five minutes.", {0.45f, 1.0f, 0.3f},
                                realTime + 4.0f};
            }
        }
        break;
    default:
        break;
    }
}

void GameScene::UpdateMaws(const Float delta_seconds)
{
    const Float blend = std::min(1.0f, delta_seconds * 12.0f);
    // A player who is the Maw: the head follows them and the body trails behind.
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        HazardState &maw = playerMaws[i];
        if (!player.active || !player.alive || player.power != PowerKind::MAW)
        {
            maw.trail.clear();
            maw.phaseTime = 0.0f;
            continue;
        }
        const FVec3 head{player.renderPosition.x, player.renderPosition.y, player.renderPosition.z};
        maw.position = head;
        maw.yaw = player.renderYaw;
        maw.renderYaw = player.renderYaw;
        maw.away = false;
        maw.gate = true;
        maw.phase = MonsterPhase::ARRIVING;
        maw.phaseTime += delta_seconds;
        maw.hunting = 0;
        maw.maw = MawState::IDLE;
        if (maw.trail.empty() || math::GetLength(head - maw.trail.front()) > 6.0f)
        {
            maw.trail.clear();
            const FVec3 back{-std::sin(maw.yaw), 0.0f, -std::cos(maw.yaw)};
            for (int s = 0; s < 80; ++s)
            {
                maw.trail.push_back(head + back * (0.2f * static_cast<Float>(s)));
            }
        }
        maw.renderPosition = head;
        if (math::GetLength(head - maw.trail.front()) > 0.2f)
        {
            maw.trail.insert(maw.trail.begin(), head);
            const size_t keep = static_cast<size_t>(MAW_SEGMENTS * MAW_SEGMENT_SPACING / 0.2f) + 12;
            if (maw.trail.size() > keep)
            {
                maw.trail.resize(keep);
            }
        }
    }
    for (size_t h = 0; h < world.hazardStates.size() && h < world.arena.hazards.size(); ++h)
    {
        if (world.arena.hazards[h].kind != HazardKind::MAW)
        {
            continue;
        }
        HazardState &maw = world.hazardStates[h];
        if (math::GetLength(maw.position - maw.renderPosition) > 6.0f || maw.trail.empty())
        {
            maw.renderPosition = maw.position;
            maw.renderYaw = maw.yaw;
            // Start with the body stretched out straight behind the head.
            maw.trail.clear();
            const FVec3 back{-std::sin(maw.yaw), 0.0f, -std::cos(maw.yaw)};
            for (int i = 0; i < 80; ++i)
            {
                maw.trail.push_back(maw.position + back * (0.2f * static_cast<Float>(i)));
            }
        }
        maw.renderPosition = math::GetLerp(maw.renderPosition, maw.position, blend);
        maw.renderYaw = math::GetWrappedAngle(maw.renderYaw + math::GetWrappedAngle(maw.yaw - maw.renderYaw) * blend);
        if (math::GetLength(maw.renderPosition - maw.trail.front()) > 0.2f)
        {
            maw.trail.insert(maw.trail.begin(), maw.renderPosition);
            const size_t keep = static_cast<size_t>(MAW_SEGMENTS * MAW_SEGMENT_SPACING / 0.2f) + 12;
            if (maw.trail.size() > keep)
            {
                maw.trail.resize(keep);
            }
        }
    }
}

void GameScene::UpdateRenderState(const Float delta_seconds)
{
    UpdateMaws(delta_seconds);
    UpdateMonsters(delta_seconds);
    const Bool client = session.mode == net::SessionMode::CLIENT;
    const Float blend = std::min(1.0f, delta_seconds * 16.0f);
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        Player &player = world.players[i];
        if (!player.active)
        {
            continue;
        }
        if (client)
        {
            player.fireFlash = std::max(0.0f, player.fireFlash - delta_seconds);
        }
        if (IsLocal(i))
        {
            player.renderPosition = player.move.position;
            player.renderYaw = player.yaw;
            player.renderPitch = player.pitch;
        }
        else if (client || player.control == PlayerControl::REMOTE)
        {
            const Float age =
                client ? math::Clamp(world.time - player.lastHeard, 0.0f, 0.1f) : 0.0f;
            const FVec3 target = player.move.position + player.move.velocity * age;
            if (math::GetLength(target - player.renderPosition) > 4.0f)
            {
                player.renderPosition = target;
            }
            else
            {
                player.renderPosition = math::GetLerp(player.renderPosition, target, blend);
            }
            player.renderYaw = math::GetWrappedAngle(
                player.renderYaw + math::GetWrappedAngle(player.yaw - player.renderYaw) * blend
            );
            player.renderPitch += (player.pitch - player.renderPitch) * blend;
        }
        else
        {
            player.renderPosition = player.move.position;
            player.renderYaw = player.yaw;
            player.renderPitch = player.pitch;
        }
        if (player.move.onGround)
        {
            player.walkPhase += LengthXZ(player.move.velocity) * delta_seconds * 1.7f;
        }
        UpdateFinisherEffects(i);
        if (player.alive && player.rocketTimer > 0.0f)
        {
            // Rectified: a firework trail streams below them.
            const FVec3 behind = player.renderPosition + FVec3{0.0f, 0.6f, 0.0f};
            {
                static const FVec3 TRAIL[] = {{1.0f, 0.6f, 0.2f}, {1.0f, 0.9f, 0.5f}, {1.0f, 0.35f, 0.75f}};
                const int bursts = std::clamp(static_cast<int>(delta_seconds / 0.012f), 1, 6);
                for (int b = 0; b < bursts; ++b)
                {
                    effects.AddSparks(behind, {0.0f, -1.0f, 0.0f}, TRAIL[trailColor++ % 3], 2);
                }
            }
        }
    }
    for (const Projectile &projectile : world.projectiles)
    {
        // Glowing shots leave a spark trail; grenades and mines only while they fly fast.
        const Float speed = math::GetLength(projectile.velocity);
        if (projectile.resting || speed < 0.5f)
        {
            continue;
        }
        FVec3 color = GetWeaponDef(WeaponId::NOVA).color;
        switch (projectile.kind)
        {
        case ProjectileKind::CRICKET:
            color = GetWeaponDef(WeaponId::CRICKET).color;
            break;
        case ProjectileKind::PEEL:
            color = GetWeaponDef(WeaponId::PEEL).color;
            break;
        case ProjectileKind::GRENADE:
        case ProjectileKind::MINE:
            if (speed < 6.0f || effectsTrailToggle)
            {
                continue;
            }
            color = {0.55f, 0.5f, 0.45f};
            break;
        default:
            break;
        }
        effects.AddSparks(projectile.position, projectile.velocity * (-1.0f / speed), color, 1);
    }
    effectsTrailToggle = !effectsTrailToggle;
}

Float GameScene::JumpscareProgress() const
{
    if (jumpscareBy < 0 || jumpscareBy >= MAX_PLAYERS || !world.players[jumpscareBy].active)
    {
        return -1.0f;
    }
    const Float t = (realTime - jumpscareStart) / JUMPSCARE_SECONDS;
    return t >= 0.0f && t < 1.0f ? t : -1.0f;
}

void GameScene::UpdateCamera(const Float delta_seconds)
{
    const Player *player = LocalPlayer();
    if (player == nullptr)
    {
        // Circle the arena inside its walls.
        const Float half_size = world.arena.boxes.empty() ? 40.0f : world.arena.bounds.max.x;
        const Float angle = realTime * 0.08f;
        cameraEye = FVec3{std::sin(angle) * half_size * 0.8f, 13.0f, std::cos(angle) * half_size * 0.8f};
        math::GetYawPitchFromDirection(FVec3{0.0f, 2.0f, 0.0f} - cameraEye, cameraYaw, cameraPitch);
        cameraTilt = FVec3{0.0f, 0.0f, 0.0f};
        // Developer aid for screenshots: EVO_PREVIEW="x y z yaw pitch" fixes the menu camera.
        if (const Char *preview = std::getenv("EVO_PREVIEW"); preview != nullptr)
        {
            Float x = 0.0f;
            Float y = 0.0f;
            Float z = 0.0f;
            if (std::sscanf(preview, "%f %f %f %f %f", &x, &y, &z, &cameraYaw, &cameraPitch) == 5)
            {
                cameraEye = FVec3{x, y, z};
            }
        }
        return;
    }
    if (player->alive)
    {
        const Float speed = LengthXZ(player->move.velocity);
        if (player->move.onGround && speed > 1.0f)
        {
            bobPhase += delta_seconds * speed * 1.15f;
        }
        const Float bob = player->move.onGround ? std::sin(bobPhase * 2.0f) * 0.035f *
                                                      math::Clamp(speed / 9.5f, 0.0f, 1.0f)
                                                : 0.0f;
        cameraEye = World::PlayerEye(*player) + FVec3{0.0f, bob - landDip, 0.0f};
        // Lean the view away from the wall while wall running.
        const FVec3 tilt_target =
            player->move.wallRunning ? player->move.wallNormal * WALL_RUN_CAMERA_TILT : FVec3{0.0f, 0.0f, 0.0f};
        cameraTilt = cameraTilt + (tilt_target - cameraTilt) * std::min(1.0f, delta_seconds * 8.0f);
        cameraYaw = player->yaw;
        cameraPitch = math::Clamp(player->pitch + hurtPitch, -1.5f, 1.5f);

        // Emoting, dancing or in a finisher: swing the camera out to watch.
        const Bool finishing = World::Finishing(*player);
        const Bool show = player->emote != Emote::NONE || player->danceTimer > 0.0f || finishing;
        thirdPerson += ((show ? 1.0f : 0.0f) - thirdPerson) * std::min(1.0f, delta_seconds * (show ? 4.0f : 8.0f));
        if (!show && thirdPerson < 0.01f)
        {
            thirdPerson = 0.0f;
            orbitAngle = player->yaw + math::PI;
        }
        if (thirdPerson > 0.0f)
        {
            orbitAngle = math::GetWrappedAngle(orbitAngle + delta_seconds * 0.35f);
            FVec3 focus = player->renderPosition + FVec3{0.0f, 1.2f, 0.0f};
            Float distance = 3.6f;
            if (const Player *partner = finishing ? FinishPartner(*player) : nullptr; partner != nullptr)
            {
                // Frame the pair from the side.
                focus = (player->renderPosition + partner->renderPosition) * 0.5f + FVec3{0.0f, 1.1f, 0.0f};
                distance = 4.6f;
            }
            const FVec3 out = math::GetNormalized(FVec3{std::sin(orbitAngle), 0.35f, std::cos(orbitAngle)});
            RayHit wall;
            if (world.arena.RayCast(focus, out, distance, wall))
            {
                distance = std::max(0.6f, wall.distance - 0.3f);
            }
            const FVec3 orbit_eye = focus + out * distance;
            Float orbit_yaw = 0.0f;
            Float orbit_pitch = 0.0f;
            math::GetYawPitchFromDirection(focus - orbit_eye, orbit_yaw, orbit_pitch);
            const Float s = thirdPerson * thirdPerson * (3.0f - 2.0f * thirdPerson);
            cameraEye = cameraEye + (orbit_eye - cameraEye) * s;
            cameraYaw = math::GetWrappedAngle(cameraYaw + math::GetWrappedAngle(orbit_yaw - cameraYaw) * s);
            cameraPitch = cameraPitch + (orbit_pitch - cameraPitch) * s;
            cameraTilt = cameraTilt * (1.0f - s);
        }
        else if (player->power == PowerKind::MAW)
        {
            // Being the Maw: a chase camera up behind the serpent's head, so you see yourself.
            const FVec3 focus = player->renderPosition + FVec3{0.0f, 2.2f, 0.0f};
            const FVec3 forward = math::GetDirectionFromYawPitch(player->yaw, std::min(player->pitch, 0.3f));
            const FVec3 out = math::GetNormalized(FVec3{0.0f, 0.0f, 0.0f} - forward + FVec3{0.0f, 0.45f, 0.0f});
            Float distance = 7.0f;
            RayHit wall;
            if (world.arena.RayCast(focus, out, distance, wall))
            {
                distance = std::max(0.8f, wall.distance - 0.3f);
            }
            cameraEye = focus + out * distance;
            cameraTilt = FVec3{0.0f, 0.0f, 0.0f};
        }
    }
    else
    {
        const Float rise = math::Clamp(realTime - deathStartTime, 0.0f, 1.5f);
        cameraEye = deathPosition + FVec3{0.0f, 1.0f + rise * 1.4f, 0.0f};
        cameraYaw = math::GetWrappedAngle(cameraYaw + delta_seconds * 0.25f);
        cameraPitch = -0.55f;
        cameraTilt = FVec3{0.0f, 0.0f, 0.0f};
    }
    const Float scare = JumpscareProgress();
    if (scare >= 0.0f)
    {
        // Jumpscare: the camera snaps in front of the zombie's face as it lunges, then eases back.
        const Player &zombie = world.players[jumpscareBy];
        const FVec3 face = World::PlayerEye(zombie) + FVec3{0.0f, -0.05f, 0.0f};
        FVec3 toward = cameraEye - face;
        toward.y = 0.0f;
        if (LengthXZ(toward) < 0.05f)
        {
            toward = ForwardXZ(zombie.renderYaw);
        }
        toward = math::GetNormalized(toward);
        const Float lunge = 1.0f - std::pow(1.0f - math::Clamp(scare / 0.2f, 0.0f, 1.0f), 3.0f);
        const FVec3 scare_eye = face + toward * (1.3f - 0.95f * lunge) + FVec3{0.0f, 0.05f, 0.0f};
        Float scare_yaw = 0.0f;
        Float scare_pitch = 0.0f;
        math::GetYawPitchFromDirection(face - scare_eye, scare_yaw, scare_pitch);
        // Snap in almost at once, then ease back out over the last quarter.
        const Float out = math::Clamp((1.0f - scare) / 0.25f, 0.0f, 1.0f);
        const Float s = std::min(math::Clamp(scare / 0.04f, 0.0f, 1.0f), out * out * (3.0f - 2.0f * out));
        cameraEye = cameraEye + (scare_eye - cameraEye) * s;
        cameraYaw = math::GetWrappedAngle(cameraYaw + math::GetWrappedAngle(scare_yaw - cameraYaw) * s);
        cameraPitch = cameraPitch + (scare_pitch - cameraPitch) * s;
        cameraTilt = cameraTilt * (1.0f - s);
        shake = std::max(shake, 0.6f * s);
    }
    if (shake > 0.0f)
    {
        cameraEye = cameraEye + FVec3{
                                    world.random.NextRange(-1, 1), world.random.NextRange(-1, 1),
                                    world.random.NextRange(-1, 1)
                                } * (shake * 0.08f);
    }
}

void GameScene::UpdateCapture(const InputFrame &input)
{
    const Bool over_ui = IsPointerOverUi();
    if (screen != Screen::IN_MATCH)
    {
        input::SetMouseCaptured(false, over_ui);
        wasCaptured = false;
        return;
    }
    if (os::IsBrowser())
    {
        input::SetMouseCaptured(true, over_ui || showScoreboard);
        const Bool captured = input::IsMouseCaptured();
        menuOpen = !captured;
        if (captured && !wasCaptured)
        {
            fireArmed = false;
        }
        wasCaptured = captured;
    }
    else
    {
        if (input.escape)
        {
            menuOpen = !menuOpen;
            fireArmed = false;
        }
        else if (menuOpen && input.firePressed && !over_ui)
        {
            menuOpen = false;
            fireArmed = false;
        }
        input::SetMouseCaptured(!menuOpen, over_ui);
    }
    if (!input.fireHeld && !menuOpen)
    {
        fireArmed = true;
    }
}

void GameScene::Render()
{
    if (!rendererReady)
    {
        return;
    }
    renderer.SetArena(world.arena);
    renderer.BeginFrame(realTime);
    const IVec2 size = window::Manager::GetInstance()->GetWindowSize(0);
    const Float aspect = size.y > 0 ? static_cast<Float>(size.x) / static_cast<Float>(size.y) : 16.0f / 9.0f;
    renderer.SetCamera(
        cameraEye, cameraYaw, cameraPitch, HorizontalToVerticalFov(options.fieldOfView, aspect), aspect,
        FVec3{0.0f, 1.0f, 0.0f} + cameraTilt + RightXZ(cameraYaw) * hurtRoll
    );
    DrawWorld();
    if (screen == Screen::MAIN_MENU)
    {
        DrawCharacterPreview();
    }
    UpdateUi();
}

void GameScene::DrawCharacterPreview()
{
    // The chosen character turns on the spot in the space right of the menu panel, standing on
    // an invisible floor in front of the camera.
    const IVec2 size = window::Manager::GetInstance()->GetWindowSize(0);
    if (size.x <= 0 || size.y <= 0)
    {
        return;
    }
    const Float width = static_cast<Float>(size.x);
    const Float aspect = width / static_cast<Float>(size.y);
    // The menu panel is 560dp wide plus its padding, centred.
    const Float panel_right = width * 0.5f + 302.0f * ui.Scale();
    const Float spare = width - panel_right;
    if (spare < width * 0.12f && std::getenv("EVO_PREVIEW") == nullptr)
    {
        return;
    }
    const Float screen_x = std::getenv("EVO_PREVIEW") != nullptr ? 0.0f : (panel_right + width) / width - 1.0f;
    const Float tan_v = std::tan(math::GetRadians(HorizontalToVerticalFov(options.fieldOfView, aspect)) * 0.5f);
    const Float tan_h = tan_v * aspect;
    // Tall enough to fill nearly half the screen, but narrow enough to fit the space beside the panel.
    constexpr Float MODEL_HEIGHT = 1.95f;
    Float distance = MODEL_HEIGHT / (0.45f * 2.0f * tan_v);
    if (std::getenv("EVO_PREVIEW") == nullptr)
    {
        distance = std::max(distance, 1.6f / (std::max(spare / width, 0.05f) * 2.0f * tan_h));
    }
    const FVec3 forward = math::GetDirectionFromYawPitch(cameraYaw, cameraPitch);
    const FVec3 right = RightXZ(cameraYaw);
    const FVec3 up = math::GetNormalized(math::GetCrossProduct(forward, right));
    const FVec3 center = cameraEye + forward * distance + right * (screen_x * tan_h * distance) +
                         up * (-0.05f * tan_v * distance);

    Player model;
    model.active = true;
    model.alive = true;
    model.character = static_cast<UInt8>(character);
    model.weapon = WeaponId::RIFLE;
    model.move.onGround = true;
    model.renderPosition = center - FVec3{0.0f, MODEL_HEIGHT * 0.5f, 0.0f};
    model.renderYaw = cameraYaw + math::PI + realTime * 0.7f;
    model.renderPitch = 0.0f;
    // Just unlocked: show off.
    if (realTime - unlockedAt < EmoteDuration(Emote::FLEX))
    {
        model.emote = Emote::FLEX;
        model.emoteTime = realTime - unlockedAt;
    }
    DrawPlayer(model);
}
} // namespace evo
