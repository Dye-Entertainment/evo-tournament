#pragma once
#include "audio/sfx.h"
#include "core/scene.h"
#include "game/bindings.h"
#include "game/characters.h"
#include "game/world.h"
#include "net/session.h"
#include "render/character_rig.h"
#include "render/effects.h"
#include "render/scene_renderer.h"
#include "render/static_model.h"
#include "ui/evo_ui.h"

#include "compiled/warning_off.h"
#include <array>
#include <deque>
#include <string>
#include "compiled/warning_on.h"

namespace evo
{
constexpr Float FEED_SECONDS = 6.0f;

[[nodiscard]]
FVec3 PickupColor(PickupKind kind);

enum class Screen : UInt8
{
    MAIN_MENU,
    CONNECTING,
    IN_MATCH
};

struct Options
{
    std::string name = "Player";
    Float sensitivity = 1.0f;
    Float fieldOfView = 100.0f;
    Float volume = 0.8f;
    Bool invertY = false;
    Bool gore = true;
    MatchSettings match;
};

struct InputFrame
{
    Float lookX = 0.0f;
    Float lookY = 0.0f;
    Float forward = 0.0f;
    Float right = 0.0f;
    Bool jump = false;
    DodgeDirection dodge = DodgeDirection::NONE;
    Bool fireHeld = false;
    Bool firePressed = false;
    // Number key slot 0-9; slots 8, 9 and 0 each hold two weapons.
    int selectSlot = -1;
    Bool melee = false;
    Bool reload = false;
    // Held: the Maw's stamina sprint.
    Bool sprint = false;
    Bool throwGrenade = false;
    Bool placeMine = false;
    int cycleWeapon = 0;
    Bool lastWeapon = false;
    Bool scoreboard = false;
    Bool escape = false;
    // An emote to start (Emote::NONE for none).
    Emote emote = Emote::NONE;
};

// The gun's model: resources/models/<name>.glb.
[[nodiscard]]
const Char *WeaponModelName(WeaponId weapon);

// What DrawPlayer hands to DrawBody: the posed player and how its suit looks right now.
struct BodyDraw
{
    const Player *player = nullptr;
    const PlayerPose *pose = nullptr;
    FVec3 base;
    Float yaw = 0.0f;
    FVec3 suit;
    Float suitGlow = 0.0f;
    Bool zombie = false;
    Bool frozen = false;
    Bool dancing = false;
    // How far into jumpscaring the local player this zombie is (0 to 1), or negative.
    Float scare = -1.0f;
    SurfaceStyle armor;
    SurfaceStyle cloth;
    // Filled in by DrawBody: where the chest and the middle of the head ended up.
    FVec3 chestWorld;
    FVec3 headWorld;
};

class GameScene final : public core::Scene
{
  public:
    GameScene();
    ~GameScene() override;
    void Update(double elapsed_seconds) override;
    void Render() override;

  private:
    struct FeedEntry
    {
        int killer = -1;
        int victim = -1;
        std::string killerName;
        std::string victimName;
        FVec3 killerColor;
        FVec3 victimColor;
        DamageSource weapon = DamageSource::RIFLE;
        Bool headshot = false;
        Float time = 0.0f;
    };

    struct Banner
    {
        std::string text;
        std::string subtext;
        FVec3 color{1.0f, 1.0f, 1.0f};
        Float until = 0.0f;
    };

    void InitializeUi();
    void LoadOptions();
    void SaveOptions() const;
    InputFrame ReadInput(Float delta_seconds);
    void StartDemo();
    void SelectArena(ArenaId arena);
    // Infected wants room to run, so picking it also picks Quarantine (you can still change it).
    void SelectMode(GameMode mode);
    void StartOffline();
    void StartHost();
    void StartJoin();
    void LeaveMatch(const std::string &reason);
    void EnterMatch();
    void UpdateMatch(Float delta_seconds, const InputFrame &input);
    void UpdateLocalPlayerHost(Float delta_seconds, const InputFrame &input);
    void UpdateLocalPlayerClient(Float delta_seconds, const InputFrame &input);
    void ApplyLook(Player &player, const InputFrame &input) const;
    void HandleWeaponInput(Player &player, const InputFrame &input);
    void SelectWeapon(Player &player, WeaponId weapon);
    void ProcessEvents();
    void HandleEvent(const GameEvent &event);
    void DrawHazards();
    // Smooths each maw's head and records the trail its body follows.
    void UpdateMaws(Float delta_seconds);
    void DrawMaw(const Hazard &hazard, const HazardState &state);
    // Players who picked up THE MAW are drawn as the serpent; this is its body for each of them.
    std::array<HazardState, MAX_PLAYERS> playerMaws{};
    Hazard playerMawHazard;
    // Monsters, gates, sky crates and power-up effects (game_scene_chaos.cpp).
    void HandleChaosEvent(const GameEvent &event);
    void UpdateMonsters(Float delta_seconds);
    void DrawMonsters();
    void DrawGazer(const Monster &monster, const FVec3 &at, Float size);
    void DrawBoomer(const Monster &monster, const FVec3 &at, Float size);
    void DrawThumper(const Monster &monster, const FVec3 &at, Float size);
    // A swirling portal in the floor at `center`, `open` from 0 (shut) to 1.
    void DrawGate(const FVec3 &center, Float open, const FVec3 &color);
    void DrawDrops();
    void DrawPowerEffects(const Player &player);
    void DrawChicken(const Player &player);
    void DrawAnvil(const FVec3 &center, Float yaw);
    void DrawGrenade(const FVec3 &center, Float spin, const FVec3 &light, Float blink);
    void DrawMine(const FVec3 &center, Float spin, const FVec3 &light, Float blink);
    // Starts the local player's melee swing animation and sound.
    void StartLocalSwing();
    void HandleShot(int shooter, WeaponId weapon, const FVec3 &origin, const FVec3 &end, UInt8 pellet_seed);
    void PlayLocalMoveSounds();
    void UpdateRenderState(Float delta_seconds);
    void UpdateCamera(Float delta_seconds);
    void UpdateCapture(const InputFrame &input);
    [[nodiscard]]
    Bool IsLocal(int player_id) const;
    [[nodiscard]]
    const Player *LocalPlayer() const;
    [[nodiscard]]
    FVec3 ViewmodelMuzzle() const;
    [[nodiscard]]
    std::string PlayerName(int player_id) const;
    [[nodiscard]]
    std::vector<int> RankedPlayers() const;

    void DrawWorld();
    void DrawPlayer(const Player &player);
    // The player's character model (everything but the gun and effects); game_scene_characters.cpp.
    void DrawBody(BodyDraw &body);
    // The character selector's model, turning on the spot beside the main menu.
    void DrawCharacterPreview();
    // Picks the character the local player plays as (if it is unlocked).
    void SelectCharacter(CharacterId character);
    // A letter typed outside a text box, for the unlock codes.
    void TypeLetter(Char letter);
    void DrawWeaponModel(WeaponId weapon, const FVec3 &position, Float yaw, Float pitch, Float scale,
                         UInt32 hidden_parts = 0);
    // A static model centred on `center`, turned by yaw and pitch, its longest side (or, with
    // `along_z`, its length front to back) `size` long. `hide_magazine` leaves out a part named
    // "magazine".
    void DrawProp(const StaticModel &model, const FVec3 &center, Float yaw, Float pitch, Float size,
                  Bool along_z = false, Bool hide_magazine = false, const FVec3 &tint = {1.0f, 1.0f, 1.0f},
                  Float emissive = 0.0f);
    // First person: the gun reloading (`progress` 0 to 1) with the off hand bringing in the ammo.
    void DrawReload(const Player &player, const FVec3 &position, Float progress);
    // The Maw's head, as the Maw power-up's pickup icon.
    void DrawMawHead(const FVec3 &position, Float yaw, Float pitch, Float scale);
    // The finisher tools. The probe's tongue wags; `extend` slides the pump's handle out (0 to 1).
    void DrawProbe(const FVec3 &position, Float yaw, Float pitch, Float scale);
    void DrawPump(const FVec3 &position, Float yaw, Float pitch, Float scale, Float extend);
    // A finisher's tool held from `grip` pointing at `tip` (the lightsaber is a blade of light).
    void DrawMeleeTool(FinisherId finisher, const FVec3 &grip, const FVec3 &tip, Float scale, Float glow = 1.0f);
    // The finisher partner of a player in one (or nullptr); the finisher preview supplies its own.
    [[nodiscard]]
    const Player *FinishPartner(const Player &player) const;
    // Clients: a finisher is over (or was cut short); lets both players go.
    void ClearFinisher(int player_id);
    void SelectFinisher(FinisherId picked);
    // The console: feeds it this frame's keys, runs a typed line, prints a line.
    void UpdateConsole();
    void RunConsoleCommand(const std::string &line);
    void ConsolePrint(const std::string &text);
    void ApplyBotSwitches();
    // Clients: runs a player's finisher clock along.
    void AdvanceFinisher(int player_id, Float delta_seconds);
    // Sounds and effects as finishers pass their moments (cuts, the stab, pump strokes).
    void UpdateFinisherEffects(int player_id);
    // Which way a player in a finisher faces: the attacker at the victim, the victim at the
    // attacker (or away, for the Rectifier).
    [[nodiscard]]
    Float FinishYaw(const Player &player, Float fallback) const;
    void DrawPickups();
    void DrawJumpPads();
    void DrawProjectiles();
    void DrawViewmodel();

    // The menus and the HUD live in resources/ui/evo.rml; these fill in its state.
    void UpdateUi();
    void FillHud();
    // Copies what the player changed in the menus into the options; true if the forms need a refresh.
    Bool SyncUiForms();
    [[nodiscard]]
    Bool IsTypingInUi() const;
    [[nodiscard]]
    Bool IsPointerOverUi() const;

    World world;
    net::Session session;
    SceneRenderer renderer;
    Effects effects;
    Sfx sfx;
    Options options;
    // The character the player picked, and which secret ones they have unlocked.
    CharacterId character = CharacterId::TROOPER;
    CharacterUnlocks unlocks;
    // The secret character from the character designer, posed like everyone else.
    // One rig per character (CharacterId order) and the models of the guns and props.
    std::array<CharacterRig, CHARACTER_COUNT> rigs;
    std::array<StaticModel, WEAPON_COUNT> weaponModels;
    StaticModel grenadeModel;
    StaticModel mineModel;
    StaticModel healthModel;
    StaticModel armorModel;
    StaticModel ammoModel;
    StaticModel hiltModel;
    // Just unlocked a character: when, so the selector can make a fuss about it.
    Float unlockedAt = -100.0f;
    Screen screen = Screen::MAIN_MENU;
    Bool rendererReady = false;
    Bool uiReady = false;
    Bool menuOpen = false;
    Bool wasCaptured = false;
    Bool fireArmed = false;
    Bool showScoreboard = false;
    Bool autoStartDone = false;
    std::string errorMessage;
    std::string joinAddress;
    std::string hostAddress;
    std::string roomCode;
    // Key bindings, and which actions were held last frame (for presses).
    Bindings bindings;
    std::array<Bool, ACTION_COUNT> previousActions{};
    Bool previousEscape = false;
    // The console: open or not, the line being typed and what it has printed.
    Bool consoleOpen = false;
    std::string consoleLine;
    std::deque<std::string> consoleLog;
    // Keys pressed this frame (SDL keycodes, with shift in the top bit) for the console.
    std::vector<UInt32> consoleKeys;
    // Console bot switches, applied to every world the host runs.
    Bool botsPaused = false;
    Int8 botCharacter = -1;
    // Changing a binding in the Controls menu: which action and slot (-1: not changing one), and
    // whether we're still waiting for the click that started it to be let go.
    struct Rebinding
    {
        int action = -1;
        int slot = 0;
        Bool waitRelease = true;
    };
    Rebinding rebinding;
    std::array<Float, 4> lastTapTime{};
    // For the reload sounds: the local player's reload timer last frame.
    Float lastReloadTimer = 0.0f;
    // Thrown things leave a trail every other frame.
    Bool effectsTrailToggle = false;
    Float wheel = 0.0f;
    std::string typedLetters;
    Float realTime = 0.0f;
    Float shake = 0.0f;
    Float recoil = 0.0f;
    // The local player's finisher pick (a FinisherId), saved in the settings.
    FinisherId finisher = FinisherId::SABER;
    // Finisher preview (EVO_FINISHERS): the pair being drawn.
    const Player *previewPartner = nullptr;
    // Each player's finisher clock last frame, to fire its sounds and effects as it passes them.
    std::array<Float, MAX_PLAYERS> lastFinishTime{};
    // Cycles the colors of Rectifier victims' spark trails.
    UInt32 trailColor = 0;
    Float landDip = 0.0f;
    Float bobPhase = 0.0f;
    Float hitMarker = 0.0f;
    // Someone's Dubstep beam is locking onto the local player: until when, and how far along.
    Float lockWarningUntil = 0.0f;
    Float lockWarning = 0.0f;
    // When each player's beam last made its wub, so a held beam pulses instead of droning.
    std::array<Float, MAX_PLAYERS> beamSoundAt{};
    Float damageFlash = 0.0f;
    // Infected: caught by a zombie, the camera snaps into its face for a jumpscare. When it
    // started, and the zombie that got us (-1: none playing).
    Float jumpscareStart = -100.0f;
    int jumpscareBy = -1;
    // How far into the jumpscare we are (0 to 1), or a negative number when none is playing.
    [[nodiscard]] Float JumpscareProgress() const;
    // Hurt feedback: how strongly each screen edge flashes (front, back, left, right), and a
    // short view punch that rolls away from the hit and kicks the view up.
    std::array<Float, 4> hurtEdges{};
    Float hurtRoll = 0.0f;
    Float hurtPitch = 0.0f;
    // 0 = first person, 1 = the camera has swung out in front to watch an emote or a dance.
    Float thirdPerson = 0.0f;
    Float orbitAngle = 0.0f;
    Float respawnRequestTimer = 0.0f;
    WeaponId previousWeapon = WeaponId::RIFLE;
    FVec3 cameraEye;
    FVec3 cameraTilt;
    Float cameraYaw = 0.0f;
    Float cameraPitch = 0.0f;
    FVec3 deathPosition;
    Float deathYaw = 0.0f;
    Float deathStartTime = 0.0f;
    std::deque<FeedEntry> feed;
    std::deque<std::pair<std::string, Float>> notices;
    Banner banner;
    Banner pickupBanner;
    EvoUi ui;
};
} // namespace evo
