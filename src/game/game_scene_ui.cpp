#include "game/game_scene.h"

#include "compiled/warning_off.h"
#include <cstdlib>
#include "compiled/warning_on.h"
#include "platform_bridge.h"

#include "os/browser.h"
#include "os/clipboard.h"
#include "ui/ui_manager.h"
#include "window/window_manager.h"

#include "compiled/warning_off.h"
#include <cctype>
#include <cstdio>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
std::string Hex(const FVec3 &color)
{
    char buffer[8];
    std::snprintf(
        buffer, sizeof(buffer), "#%02x%02x%02x", static_cast<int>(math::Clamp(color.x, 0, 1) * 255),
        static_cast<int>(math::Clamp(color.y, 0, 1) * 255), static_cast<int>(math::Clamp(color.z, 0, 1) * 255)
    );
    return buffer;
}

const Char *CrosshairName(const WeaponId weapon)
{
    switch (weapon)
    {
    case WeaponId::NOVA:
        return "nova";
    case WeaponId::RAIL:
        return "rail";
    case WeaponId::SCATTER:
        return "scatter";
    case WeaponId::DUBSTEP:
        return "dubstep";
    case WeaponId::PEEL:
        return "ripper";
    case WeaponId::CRICKET:
        return "cricket";
    case WeaponId::GRAV:
    case WeaponId::SINGULARITY:
        return "nova";
    case WeaponId::SHRINK:
    case WeaponId::SWAP:
    case WeaponId::FREEZE:
        return "rail";
    case WeaponId::CLUCKER:
    case WeaponId::BEES:
        return "ripper";
    case WeaponId::ANVIL:
    case WeaponId::BOWLING:
        return "nova";
    case WeaponId::POLYMORPH:
        return "rail";
    default:
        return "rifle";
    }
}

std::string Ordinal(const int rank)
{
    const int mod100 = rank % 100;
    const Char *suffix = "th";
    if (mod100 < 11 || mod100 > 13)
    {
        switch (rank % 10)
        {
        case 1:
            suffix = "st";
            break;
        case 2:
            suffix = "nd";
            break;
        case 3:
            suffix = "rd";
            break;
        default:
            break;
        }
    }
    return std::to_string(rank) + suffix;
}

const Char *SkillName(const Float skill)
{
    if (skill < 0.2f)
    {
        return "Novice";
    }
    if (skill < 0.4f)
    {
        return "Average";
    }
    if (skill < 0.6f)
    {
        return "Skilled";
    }
    if (skill < 0.8f)
    {
        return "Masterful";
    }
    return "Godlike";
}
} // namespace

void GameScene::InitializeUi()
{
    uiReady = ui.Initialize(std::string(EVO_RESOURCE_DIR) + "/ui");
    if (!uiReady)
    {
        return;
    }
    for (int c = 0; c < CHARACTER_COUNT; ++c)
    {
        ui.OnAction("character" + std::to_string(c), [this, c] { SelectCharacter(static_cast<CharacterId>(c)); });
    }
    for (int f = 0; f < FINISHER_COUNT; ++f)
    {
        ui.OnAction("finisher" + std::to_string(f), [this, f] { SelectFinisher(static_cast<FinisherId>(f)); });
    }
    ui.OnAction("instant", [this] { StartOffline(); });
    ui.OnAction("host", [this] { StartHost(); });
    ui.OnAction("join", [this] { StartJoin(); });
    ui.OnAction("cancel", [this] { StartDemo(); });
    ui.OnAction("leave", [this] { StartDemo(); });
    ui.OnAction("error-ok", [this] { errorMessage.clear(); });
    for (int i = 0; i < ARENA_COUNT; ++i)
    {
        ui.OnAction("arena" + std::to_string(i), [this, i] { SelectArena(static_cast<ArenaId>(i)); });
    }
    for (int i = 0; i < GAME_MODE_COUNT; ++i)
    {
        ui.OnAction("mode" + std::to_string(i), [this, i] { SelectMode(static_cast<GameMode>(i)); });
    }
    ui.OnAction(
        "resume",
        [this]
        {
            menuOpen = false;
            fireArmed = false;
        }
    );
    ui.OnAction(
        "copy",
        [this]
        {
            os::SetClipboardText(bridge::InviteLink(roomCode));
            notices.emplace_back("Invite link copied", realTime);
        }
    );

    // Controls: a button per binding starts listening for a new key; see ReadInput.
    for (int a = 0; a < ACTION_COUNT; ++a)
    {
        for (int slot = 0; slot < BINDING_SLOTS; ++slot)
        {
            ui.OnAction("bind" + std::to_string(a) + "_" + std::to_string(slot),
                        [this, a, slot]
                        {
                            rebinding = Rebinding{};
                            rebinding.action = a;
                            rebinding.slot = slot;
                        });
        }
    }
    ui.OnAction(
        "bindReset",
        [this]
        {
            bindings = Bindings::Defaults();
            bindings.Save();
            rebinding = Rebinding{};
        }
    );

    UiState &s = ui.State();
    s.name = options.name;
    s.botCount = options.match.botCount;
    s.botSkill = options.match.botSkill;
    s.fragLimit = options.match.fragLimit;
    s.timeLimit = static_cast<Int32>(options.match.timeLimitSeconds / 60.0f);
    s.sensitivity = options.sensitivity;
    s.fov = options.fieldOfView;
    s.volume = options.volume;
    s.invertY = options.invertY;
    s.gore = options.gore;
    s.hostPort = hostAddress;
    s.joinText = joinAddress;
    s.roomCodes = net::UsesRoomCodes();
    s.onlineHelp = s.roomCodes ? "Hosting opens a room with a short code. Friends join with the code or your "
                                 "invite link; the host's browser runs the match and its bots (peer-to-peer WebRTC)."
                               : "Hosting listens on the UDP port above. Friends join with your-ip:port.";
    ui.Commit(true);
}

Bool GameScene::IsTypingInUi() const
{
    return uiReady && ui::Manager::GetInstance()->IsTextInputFocused();
}

Bool GameScene::IsPointerOverUi() const
{
    return uiReady && ui::Manager::GetInstance()->IsPointerOverUi();
}

Bool GameScene::SyncUiForms()
{
    // The document writes the form fields straight into the UI state; copy them into the options.
    UiState &s = ui.State();
    Bool forms_dirty = false;
    Bool changed = false;
    if (s.name != options.name)
    {
        options.name = s.name.empty() ? "Player" : s.name.substr(0, MAX_NAME_LENGTH);
    }
    if (s.roomCodes)
    {
        std::string upper = s.joinText;
        for (char &c : upper)
        {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        if (upper != s.joinText)
        {
            s.joinText = upper;
            forms_dirty = true;
        }
    }
    joinAddress = s.joinText;
    hostAddress = s.hostPort;

    const Int32 bots = std::clamp(s.botCount, 0, MAX_PLAYERS - 1);
    const Bool bots_changed = bots != options.match.botCount || s.botSkill != options.match.botSkill;
    if (bots_changed)
    {
        options.match.botCount = bots;
        options.match.botSkill = math::Clamp(s.botSkill, 0.0f, 1.0f);
        changed = true;
        if (screen == Screen::IN_MATCH &&
            (session.mode == net::SessionMode::OFFLINE || session.mode == net::SessionMode::HOST))
        {
            session.SetBots(world, options.match.botCount, options.match.botSkill);
        }
    }
    const auto frag_limit = static_cast<Int16>(std::clamp(s.fragLimit, 5, 50));
    const Float time_limit = static_cast<Float>(std::clamp(s.timeLimit, 2, 30)) * 60.0f;
    if (frag_limit != options.match.fragLimit || time_limit != options.match.timeLimitSeconds)
    {
        options.match.fragLimit = frag_limit;
        options.match.timeLimitSeconds = time_limit;
    }
    if (s.sensitivity != options.sensitivity || s.fov != options.fieldOfView || s.invertY != options.invertY)
    {
        options.sensitivity = math::Clamp(s.sensitivity, 0.1f, 5.0f);
        options.fieldOfView = math::Clamp(s.fov, 80.0f, 120.0f);
        options.invertY = s.invertY;
        changed = true;
    }
    if (s.gore != options.gore)
    {
        options.gore = s.gore;
        effects.SetGore(options.gore);
        changed = true;
    }
    if (s.volume != options.volume)
    {
        options.volume = math::Clamp(s.volume, 0.0f, 1.0f);
        sfx.SetMasterVolume(options.volume);
        changed = true;
    }
    if (changed)
    {
        SaveOptions();
    }
    return forms_dirty;
}

void GameScene::UpdateUi()
{
    if (!uiReady)
    {
        return;
    }
    const Bool forms_dirty = SyncUiForms();
    UiState &s = ui.State();
    s.screen = screen == Screen::MAIN_MENU ? "menu" : screen == Screen::CONNECTING ? "connecting" : "match";
    if (screen == Screen::MAIN_MENU && std::getenv("EVO_PREVIEW") != nullptr)
    {
        s.screen = "preview";
    }
    s.characters.resize(CHARACTER_COUNT);
    for (int c = 0; c < CHARACTER_COUNT; ++c)
    {
        const auto id = static_cast<CharacterId>(c);
        UiCharacter &card = s.characters[static_cast<size_t>(c)];
        card.name = GetCharacterInfo(id).name;
        card.action = "character" + std::to_string(c);
        card.selected = id == character;
        card.locked = !unlocks.IsUnlocked(id);
    }
    s.characterDescription = GetCharacterInfo(character).description;
    s.finishers.resize(FINISHER_COUNT);
    for (int f = 0; f < FINISHER_COUNT; ++f)
    {
        UiCharacter &card = s.finishers[static_cast<size_t>(f)];
        card.name = FinisherName(static_cast<FinisherId>(f));
        card.action = "finisher" + std::to_string(f);
        card.selected = f == static_cast<int>(finisher);
    }
    s.finisherDescription = FinisherDescription(finisher);
    const Float since_unlock = realTime - unlockedAt;
    s.unlockAlpha = since_unlock < 5.0f ? math::Clamp((5.0f - since_unlock) / 1.0f, 0.0f, 1.0f) : 0.0f;
    s.skillName = SkillName(options.match.botSkill);
    s.mode = static_cast<Int32>(options.match.mode);
    s.modeDescription = GameModeDescription(options.match.mode);
    s.arena = static_cast<Int32>(options.match.arena);
    s.arenaDescription = ArenaDescription(options.match.arena);
    s.error = errorMessage;
    s.consoleOpen = consoleOpen;
    s.consoleLine = consoleLine;
    s.consoleLog.clear();
    for (const std::string &text : consoleLog)
    {
        s.consoleLog.push_back({text, 1.0f});
    }
    if (screen == Screen::CONNECTING)
    {
        const int dots = static_cast<int>(realTime * 3.0f) % 4;
        s.connectStatus = session.TransportStatus();
        if (s.connectStatus.empty())
        {
            s.connectStatus = "Contacting host";
        }
        s.connectStatus += std::string(static_cast<size_t>(dots), '.');
    }
    s.bindings.resize(ACTION_COUNT);
    for (int a = 0; a < ACTION_COUNT; ++a)
    {
        UiBinding &row = s.bindings[static_cast<size_t>(a)];
        const auto action = static_cast<Action>(a);
        row.label = ActionLabel(action);
        const auto name = [](const Binding binding)
        {
            const std::string text = BindingName(binding);
            return text.empty() ? std::string("-") : text;
        };
        row.listening0 = rebinding.action == a && rebinding.slot == 0;
        row.listening1 = rebinding.action == a && rebinding.slot == 1;
        row.key0 = row.listening0 ? "press a key" : name(bindings.Of(action)[0]);
        row.key1 = row.listening1 ? "press a key" : name(bindings.Of(action)[1]);
        row.action0 = "bind" + std::to_string(a) + "_0";
        row.action1 = "bind" + std::to_string(a) + "_1";
    }
    s.rebinding = rebinding.action >= 0;
    s.reloadKey = bindings.Hint(Action::RELOAD);
    s.grenadeKey = bindings.Hint(Action::GRENADE);
    s.mineKey = bindings.Hint(Action::MINE);
    s.sprintKey = bindings.Hint(Action::SPRINT);
    if (screen == Screen::IN_MATCH)
    {
        FillHud();
    }
    else
    {
        s.pause = false;
        s.scoreboard = false;
    }
    ui.Commit(forms_dirty);
}

void GameScene::FillHud()
{
    UiState &s = ui.State();
    const IVec2 size = window::Manager::GetInstance()->GetWindowSize(0);
    const auto width = static_cast<Float>(size.x);
    const auto height = static_cast<Float>(size.y);
    const Float scale = ui.Scale();
    const Player *player = LocalPlayer();

    s.damage = math::Clamp(damageFlash, 0.0f, 1.0f);
    const Float base = s.damage * 0.35f;
    s.hurtTop = math::Clamp(base + hurtEdges[0], 0.0f, 1.0f);
    s.hurtBottom = math::Clamp(base + hurtEdges[1], 0.0f, 1.0f);
    s.hurtLeft = math::Clamp(base + hurtEdges[2], 0.0f, 1.0f);
    s.hurtRight = math::Clamp(base + hurtEdges[3], 0.0f, 1.0f);
    s.lowHealth = 0.0f;
    const Float scare = JumpscareProgress();
    // A hard flash the instant it hits, flickering as the face holds, then fading out.
    s.jumpscare = scare < 0.0f ? 0.0f
                               : math::Clamp((scare < 0.06f ? 1.0f : 0.55f + 0.25f * std::sin(realTime * 45.0f)) *
                                                 std::min(1.0f, (1.0f - scare) / 0.3f),
                                             0.0f, 1.0f);
    if (player != nullptr && player->alive && player->health <= 35)
    {
        // A heartbeat: two quick pulses a second, stronger the closer to death.
        const Float beat = std::fmod(realTime * 1.25f, 1.0f);
        const Float pulse = std::exp(-beat * 9.0f) + 0.6f * std::exp(-std::fabs(beat - 0.22f) * 14.0f);
        const Float danger = 1.0f - static_cast<Float>(std::max<int>(player->health, 0)) / 35.0f;
        s.lowHealth = math::Clamp((0.25f + 0.5f * danger) * (0.55f + 0.45f * pulse), 0.0f, 1.0f);
    }
    s.alive = player != nullptr && player->alive;
    s.showStamina = false;
    s.respawn = !s.alive && player != nullptr && world.match.phase == MatchPhase::PLAYING;
    s.respawnAlpha = 0.6f + 0.4f * std::sin(realTime * 4.0f);

    // Names over the other players' heads.
    s.nameplates.clear();
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &other = world.players[i];
        if (!other.active || !other.alive || IsLocal(i))
        {
            continue;
        }
        const FVec3 head = other.renderPosition + FVec3{0.0f, 2.15f, 0.0f};
        const Float distance = math::GetLength(head - cameraEye);
        if (distance > 45.0f || !world.arena.HasLineOfSight(cameraEye, head))
        {
            continue;
        }
        FVec2 screen_position;
        if (!renderer.Project(head, screen_position, width, height))
        {
            continue;
        }
        UiNameplate plate;
        plate.name = other.name;
        plate.color = Hex(PlayerColor(other.colorIndex));
        plate.alpha = math::Clamp((45.0f - distance) / 10.0f, 0.0f, 1.0f);
        plate.size = math::Clamp(20.0f - distance * 0.15f, 13.0f, 20.0f);
        plate.x = screen_position.x / scale;
        plate.y = screen_position.y / scale;
        s.nameplates.push_back(plate);
    }

    // A health bar over a hurt Maw.
    for (size_t h = 0; h < world.hazardStates.size() && h < world.arena.hazards.size(); ++h)
    {
        const HazardState &maw = world.hazardStates[h];
        if (world.arena.hazards[h].kind != HazardKind::MAW || maw.away || maw.health >= MAW_HEALTH || maw.health <= 0)
        {
            continue;
        }
        const FVec3 above = maw.renderPosition + FVec3{0.0f, 3.6f, 0.0f};
        const Float distance = math::GetLength(above - cameraEye);
        FVec2 screen_position;
        if (distance > 50.0f || !renderer.Project(above, screen_position, width, height))
        {
            continue;
        }
        constexpr int BLOCKS = 12;
        const int filled = std::clamp(static_cast<int>(std::ceil(static_cast<Float>(maw.health) * BLOCKS / MAW_HEALTH)), 1, BLOCKS);
        UiNameplate plate;
        plate.name = std::string(maw.rageTimer > 0.0f ? "ENRAGED MAW " : "THE MAW ");
        for (int k = 0; k < BLOCKS; ++k)
        {
            plate.name += k < filled ? "\u2588" : "\u2591";
        }
        plate.color = maw.rageTimer > 0.0f ? "#ff3020" : "#e05080";
        plate.alpha = math::Clamp((50.0f - distance) / 10.0f, 0.0f, 1.0f);
        plate.size = 18.0f;
        plate.x = screen_position.x / scale;
        plate.y = screen_position.y / scale;
        s.nameplates.push_back(plate);
    }

    // Power-ups are marked wherever they are, even through walls, with how far away they are.
    for (const Drop &drop : world.drops)
    {
        if (!IsPowerPickup(drop.kind))
        {
            continue;
        }
        const FVec3 orb = drop.landing + FVec3{0.0f, World::DropHeight(drop) + 2.6f, 0.0f};
        FVec2 screen_position;
        if (!renderer.Project(orb, screen_position, width, height))
        {
            continue;
        }
        const Float distance = math::GetLength(orb - cameraEye);
        UiNameplate plate;
        plate.name = std::string("\u2605 ") + PowerName(PowerOf(drop.kind)) + "  " +
                     std::to_string(static_cast<int>(distance)) + "m";
        plate.color = Hex(PowerColor(PowerOf(drop.kind)));
        plate.alpha = 0.75f + 0.25f * std::sin(realTime * 5.0f);
        plate.size = math::Clamp(24.0f - distance * 0.1f, 17.0f, 24.0f);
        plate.x = screen_position.x / scale;
        plate.y = screen_position.y / scale;
        s.nameplates.push_back(plate);
    }

    if (s.alive)
    {
        s.crosshair = CrosshairName(player->weapon);
        s.hit = math::Clamp(hitMarker / 0.22f, 0.0f, 1.0f);
        s.health = std::max<int>(player->health, 0);
        s.armor = player->armor;
        s.healthLow = player->health <= 30;
        s.healthAlpha = s.healthLow ? 0.6f + 0.4f * std::sin(realTime * 8.0f) : 1.0f;
        const int weapon = static_cast<int>(player->weapon);
        const WeaponDef &def = GetWeaponDef(player->weapon);
        s.weaponName = def.name;
        s.weaponColor = Hex(def.color);
        s.ammo = player->ammo[weapon];
        s.magazine = WeaponMagazine(player->weapon);
        if (player->reloadTimer > 0.0f && lastReloadTimer <= 0.0f)
        {
            sfx.Play(Sound::SWITCH, 0.6f);
        }
        else if (player->reloadTimer <= 0.0f && lastReloadTimer > 0.0f && player->ammo[weapon] > 0)
        {
            sfx.Play(Sound::PICKUP_AMMO, 0.5f);
        }
        lastReloadTimer = player->reloadTimer;
        s.reloading = player->reloadTimer > 0.0f;
        s.reloadProgress = s.reloading ? math::Clamp(1.0f - player->reloadTimer / WeaponReloadTime(player->weapon), 0.0f, 1.0f)
                                       : 0.0f;
        s.slots.resize(WEAPON_COUNT);
        for (int w = 0; w < WEAPON_COUNT; ++w)
        {
            UiWeaponSlot &slot = s.slots[static_cast<size_t>(w)];
            const auto id = static_cast<WeaponId>(w);
            slot.owned = player->hasWeapon[w];
            slot.selected = w == weapon;
            // Keys 1-3 hold one weapon each; 4 to 0 hold two that the key toggles between.
            static const Char *const KEYS[WEAPON_COUNT] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "8",
                                                           "9", "0", "5", "6", "7", "4", "7", "5", "4"};
            static const Char *const SHORT[WEAPON_COUNT] = {"PULSE",  "NOVA",   "RAIL", "SCATTER", "DUBSTEP",
                                                            "PEEL", "CRICKET", "GRAV", "SHRINK", "SWAP",
                                                            "HOLE",   "FREEZE", "CLUCK", "BEES",   "ANVIL",
                                                            "POULTRY", "BOWL", "EYE",   "BOOMER", "JELLY"};
            slot.label = std::string(KEYS[w]) + " " + SHORT[w];
            // One row per key from 4 up (keys 1-3 share the top row), each key's weapons side by side.
            static const int ROW[WEAPON_COUNT] = {0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 5, 6, 7, 2, 3, 4, 1, 4, 2, 1};
            static const int COLUMN[WEAPON_COUNT] = {0, 1, 2, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2};
            slot.x = COLUMN[w] * 60;
            slot.y = ROW[w] * 30;
            slot.color = slot.owned ? Hex(GetWeaponDef(id).color) : "#6e6e78";
            slot.ammo = slot.owned ? std::to_string(player->ammo[w]) : "-";
        }
        s.grenades = player->grenades;
        s.mines = player->mines;
        const Bool locking = player->weapon == WeaponId::DUBSTEP && player->lockTarget >= 0 &&
                             world.time - player->lockLast < DUBSTEP_LOCK_GAP;
        s.lock = locking ? math::Clamp(player->lockTime / DUBSTEP_LOCK_SECONDS, 0.0f, 1.0f) : 0.0f;
        s.lockedOn = realTime < lockWarningUntil ? lockWarning : 0.0f;
        s.power.clear();
        s.powerLeft = 0.0f;
        s.showStamina = player->power == PowerKind::MAW && player->alive;
        s.stamina = player->stamina;
        s.exhausted = player->exhausted;
        if (player->power != PowerKind::NONE && player->powerTimer > 0.0f)
        {
            s.power = PowerName(player->power);
            s.powerColor = Hex(PowerColor(player->power));
            s.powerLeft = math::Clamp(player->powerTimer / PowerSeconds(player->power), 0.0f, 1.0f);
        }
        else if (player->infected)
        {
            s.power = "INFECTED: TOUCH SURVIVORS  -  FIRE TO VOMIT";
            s.powerColor = Hex(FVec3{0.45f, 1.0f, 0.3f});
            s.powerLeft = 1.0f - math::Clamp(player->fireCooldown / VOMIT_COOLDOWN, 0.0f, 1.0f);
        }
        else if (player->chickenTimer > 0.0f)
        {
            s.power = "YOU'RE A CHICKEN";
            s.powerColor = Hex(GetWeaponDef(WeaponId::POLYMORPH).color);
            s.powerLeft = math::Clamp(player->chickenTimer / CHICKEN_SECONDS, 0.0f, 1.0f);
        }
    }
    else
    {
        s.powerLeft = 0.0f;
    }

    const int seconds = static_cast<int>(std::ceil(world.match.timeRemaining));
    char timer[16];
    std::snprintf(timer, sizeof(timer), "%d:%02d", seconds / 60, seconds % 60);
    s.timer = timer;
    s.timerLow = seconds < 30;
    s.matchFragLimit = world.settings.fragLimit;
    s.matchLine = "FRAG LIMIT " + std::to_string(world.settings.fragLimit);
    s.matchLineColor = "#aaaab9";
    if (world.InfectedMode())
    {
        int survivors = 0;
        int zombies = 0;
        for (const Player &p : world.players)
        {
            if (p.active)
            {
                (p.infected ? zombies : survivors) += 1;
            }
        }
        if (zombies == 0)
        {
            s.matchLine = "THE OUTBREAK IS COMING...";
            s.matchLineColor = "#d6ff8a";
        }
        else
        {
            s.matchLine = std::to_string(survivors) + " SURVIVOR" + (survivors == 1 ? "" : "S") + "  -  " +
                          std::to_string(zombies) + " INFECTED";
            s.matchLineColor = player != nullptr && player->infected ? "#8aff5a" : "#ffd27a";
        }
    }

    // Placement and lead over the best other player.
    const std::vector<int> ranked = RankedPlayers();
    s.hasRank = player != nullptr;
    if (player != nullptr)
    {
        int rank = 1;
        int best_other = -1000;
        for (const int id : ranked)
        {
            if (id == session.localPlayer)
            {
                break;
            }
            ++rank;
        }
        for (const int id : ranked)
        {
            if (id != session.localPlayer)
            {
                best_other = std::max<int>(best_other, world.players[id].frags);
            }
        }
        s.rank = Ordinal(rank);
        s.rankFirst = rank == 1;
        s.rankOf = "of " + std::to_string(ranked.size());
        s.fragsText = std::to_string(player->frags) + " frags";
        s.lead.clear();
        if (best_other > -1000)
        {
            const int lead = player->frags - best_other;
            s.lead = lead >= 0 ? "+" + std::to_string(lead) : std::to_string(lead);
            s.leadGood = lead >= 0;
        }
    }

    s.feed.clear();
    for (const FeedEntry &entry : feed)
    {
        UiFeedEntry item;
        const Float age = realTime - entry.time;
        item.alpha = math::Clamp((FEED_SECONDS - age) / 0.8f, 0.0f, 1.0f);
        item.suicide = entry.killer == entry.victim;
        item.involved = entry.killer == session.localPlayer || entry.victim == session.localPlayer;
        item.killer = entry.killerName;
        item.killerColor = Hex(entry.killerColor);
        item.victim = entry.victimName;
        item.victimColor = Hex(entry.victimColor);
        item.weapon = std::string("  [") + DamageSourceName(entry.weapon) + (entry.headshot ? " HS" : "") + "]  ";
        s.feed.push_back(item);
    }

    s.status.clear();
    if (session.mode == net::SessionMode::HOST && net::UsesRoomCodes())
    {
        s.status = "ROOM " + roomCode + "  -  " + std::to_string(session.RemotePlayerCount(world)) +
                   " friend(s)  -  Esc for invite link";
    }
    else if (session.mode == net::SessionMode::HOST)
    {
        s.status = "HOSTING ON PORT " + roomCode + "  -  " + std::to_string(session.RemotePlayerCount(world)) +
                   " friend(s)";
    }
    else if (session.mode == net::SessionMode::CLIENT)
    {
        s.status = "ONLINE  -  " + session.address;
    }
    s.notices.clear();
    for (const auto &[message, time] : notices)
    {
        s.notices.push_back({message, math::Clamp((6.0f - (realTime - time)) / 0.8f, 0.0f, 1.0f)});
    }

    s.bannerAlpha = realTime < banner.until ? math::Clamp((banner.until - realTime) / 0.5f, 0.0f, 1.0f) : 0.0f;
    s.banner = banner.text;
    s.bannerSub = banner.subtext;
    s.bannerColor = Hex(banner.color);
    s.pickupAlpha =
        realTime < pickupBanner.until ? math::Clamp((pickupBanner.until - realTime) / 0.5f, 0.0f, 1.0f) : 0.0f;
    s.pickup = pickupBanner.text;
    s.pickupColor = Hex(pickupBanner.color);

    // Scoreboard (Tab, and at the end of the match).
    s.scoreboard = showScoreboard && !menuOpen;
    if (s.scoreboard)
    {
        s.scoreTitle = "SCOREBOARD";
        if (world.match.phase == MatchPhase::ENDED)
        {
            s.scoreTitle = world.match.winner >= 0 ? PlayerName(world.match.winner) + " WINS" : "MATCH OVER";
            if (world.InfectedMode())
            {
                s.scoreTitle = world.match.survivorsWon ? "THE SURVIVORS HELD OUT" : "EVERYONE WAS INFECTED";
            }
        }
        s.scores.clear();
        int rank = 1;
        for (const int id : ranked)
        {
            const Player &p = world.players[id];
            UiScoreRow row;
            row.rank = rank++;
            row.name = p.name;
            row.color = Hex(PlayerColor(p.colorIndex));
            row.local = IsLocal(id);
            row.frags = p.frags;
            row.deaths = p.deaths;
            if (p.infected)
            {
                row.tag = "ZOMBIE";
                row.color = Hex(FVec3{0.45f, 0.85f, 0.3f});
            }
            else if (p.control == PlayerControl::BOT)
            {
                row.tag = "BOT";
            }
            else if (id == 0 && session.mode != net::SessionMode::OFFLINE)
            {
                row.tag = "HOST";
            }
            s.scores.push_back(row);
        }
    }

    // Pause menu
    s.pause = menuOpen;
    if (menuOpen)
    {
        s.pauseTitle = os::IsBrowser() ? "CLICK THE ARENA TO PLAY" : "PAUSED";
        s.isHost = session.mode == net::SessionMode::HOST;
        s.roomCodeText = net::UsesRoomCodes() ? "Room code: " + roomCode : roomCode;
        s.inviteLink = s.isHost && net::UsesRoomCodes() ? bridge::InviteLink(roomCode) : "";
        s.friends = std::to_string(session.RemotePlayerCount(world)) + " friend(s) connected";
        s.connectedTo = session.mode == net::SessionMode::CLIENT ? "Connected to " + session.address : "";
        s.showBots = session.mode == net::SessionMode::OFFLINE || session.mode == net::SessionMode::HOST;
        s.showResume = !os::IsBrowser();
    }
}
} // namespace evo
