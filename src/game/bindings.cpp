#include "game/bindings.h"
#include "platform_bridge.h"

#include "input/keyboard_key.h"
#include "input/mouse_button.h"

#include "compiled/warning_off.h"
#include <utility>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
using K = input::KeyboardKey;

Binding Key(const K key)
{
    return static_cast<Binding>(key);
}

Binding Mouse(const input::MouseButton button)
{
    return MOUSE_BINDING + static_cast<Binding>(button);
}

// In input::KeyboardKey order, starting after None.
constexpr const Char *KEY_NAMES[] = {
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W",
    "X", "Y", "Z", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "Esc", "Enter", "Tab", "Backspace", "Space",
    "Left Shift", "Right Shift", "Left Ctrl", "Right Ctrl", "Left Alt", "Right Alt", "Left", "Right", "Up", "Down",
    "Insert", "Delete", "Home", "End", "Page Up", "Page Down", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9",
    "F10", "F11", "F12", "Caps Lock"};
static_assert(sizeof(KEY_NAMES) / sizeof(KEY_NAMES[0]) == static_cast<size_t>(K::Count) - 1,
              "KEY_NAMES must follow input::KeyboardKey");

// In input::MouseButton order.
constexpr const Char *MOUSE_NAMES[] = {"Mouse Left", "Mouse Middle", "Mouse Right"};
static_assert(sizeof(MOUSE_NAMES) / sizeof(MOUSE_NAMES[0]) == static_cast<size_t>(input::MouseButton::Count),
              "MOUSE_NAMES must follow input::MouseButton");

// Setting names: stable, so saved bindings survive reordering the enum.
constexpr const Char *ACTION_IDS[ACTION_COUNT] = {
    "forward", "back",     "left",     "right",    "jump",     "dodge",    "sprint",   "fire",
    "reload",  "melee",    "grenade",  "mine",     "lastWeapon", "scoreboard", "weapon1", "weapon2",
    "weapon3", "weapon4",  "weapon5",  "weapon6",  "weapon7",  "weapon8",  "weapon9",  "weapon0",
    "emote",   "emote1",   "emote2",   "emote3",   "emote4",   "emote5",   "emote6"};

constexpr const Char *ACTION_LABELS[ACTION_COUNT] = {
    "Move forward",  "Move back",     "Move left",      "Move right",    "Jump (twice: double jump)",
    "Dodge",         "Sprint (as the Maw)", "Fire",     "Reload",        "Melee blade",
    "Grenade",       "Proximity mine", "Last weapon",   "Scoreboard",    "Weapon 1",
    "Weapon 2",      "Weapon 3",      "Weapon 4",       "Weapon 5",      "Weapon 6",
    "Weapon 7",      "Weapon 8",      "Weapon 9",       "Weapon 0",      "Random emote",
    "Emote: disco",  "Emote: chicken", "Emote: flex",   "Emote: laugh",  "Emote: wave",
    "Emote: play dead"};
} // namespace

Bindings Bindings::Defaults()
{
    Bindings b;
    const auto set = [&b](const Action action, const Binding first, const Binding second = NO_BINDING)
    { b.keys[static_cast<size_t>(action)] = {first, second}; };
    set(Action::FORWARD, Key(K::W), Key(K::Up));
    set(Action::BACK, Key(K::S), Key(K::Down));
    set(Action::LEFT, Key(K::A), Key(K::Left));
    set(Action::RIGHT, Key(K::D), Key(K::Right));
    set(Action::JUMP, Key(K::Space));
    set(Action::DODGE, Key(K::LShift));
    set(Action::SPRINT, Key(K::LShift));
    set(Action::FIRE, Mouse(input::MouseButton::Left));
    set(Action::RELOAD, Key(K::R));
    set(Action::MELEE, Key(K::T), Mouse(input::MouseButton::Middle));
    set(Action::GRENADE, Key(K::G), Mouse(input::MouseButton::Right));
    set(Action::MINE, Key(K::F));
    set(Action::LAST_WEAPON, Key(K::Q));
    set(Action::SCOREBOARD, Key(K::Tab));
    const K numbers[10] = {K::Num1, K::Num2, K::Num3, K::Num4, K::Num5, K::Num6, K::Num7, K::Num8, K::Num9, K::Num0};
    for (int i = 0; i < 10; ++i)
    {
        set(static_cast<Action>(static_cast<int>(Action::WEAPON_1) + i), Key(numbers[i]));
    }
    set(Action::EMOTE_RANDOM, Key(K::E));
    const K emotes[6] = {K::Z, K::X, K::C, K::V, K::B, K::N};
    for (int i = 0; i < 6; ++i)
    {
        set(static_cast<Action>(static_cast<int>(Action::EMOTE_1) + i), Key(emotes[i]));
    }
    return b;
}

Bindings Bindings::Load()
{
    Bindings b = Defaults();
    for (int a = 0; a < ACTION_COUNT; ++a)
    {
        const std::string saved = bridge::LoadSetting(std::string("bind_") + ACTION_IDS[a], "?");
        if (saved == "?")
        {
            continue;
        }
        // "first,second"; either may be empty (unbound).
        const size_t comma = saved.find(',');
        const std::string first = saved.substr(0, comma);
        const std::string second = comma == std::string::npos ? "" : saved.substr(comma + 1);
        b.keys[static_cast<size_t>(a)] = {BindingFromName(first), BindingFromName(second)};
    }
    return b;
}

void Bindings::Save() const
{
    for (int a = 0; a < ACTION_COUNT; ++a)
    {
        const auto &slots = keys[static_cast<size_t>(a)];
        bridge::SaveSetting(std::string("bind_") + ACTION_IDS[a], BindingName(slots[0]) + "," + BindingName(slots[1]));
    }
}

void Bindings::Assign(const Action action, const int slot, const Binding input)
{
    if (slot < 0 || slot >= BINDING_SLOTS)
    {
        return;
    }
    if (input != NO_BINDING)
    {
        const auto sharable = [](const Action x, const Action y)
        {
            return (x == Action::DODGE && y == Action::SPRINT) || (x == Action::SPRINT && y == Action::DODGE);
        };
        for (int a = 0; a < ACTION_COUNT; ++a)
        {
            const auto other = static_cast<Action>(a);
            if (sharable(action, other))
            {
                continue;
            }
            for (Binding &existing : keys[static_cast<size_t>(a)])
            {
                if (existing == input)
                {
                    existing = NO_BINDING;
                }
            }
        }
    }
    keys[static_cast<size_t>(action)][static_cast<size_t>(slot)] = input;
}

std::string Bindings::Hint(const Action action) const
{
    // Short enough for a keycap on the HUD.
    static const std::pair<const Char *, const Char *> SHORT[] = {
        {"Mouse Left", "M1"}, {"Mouse Right", "M2"}, {"Mouse Middle", "M3"}, {"Left Shift", "Shift"},
        {"Right Shift", "RShift"}, {"Left Ctrl", "Ctrl"}, {"Right Ctrl", "RCtrl"}, {"Left Alt", "Alt"},
        {"Right Alt", "RAlt"}, {"Caps Lock", "Caps"}, {"Backspace", "Bksp"}, {"Page Up", "PgUp"},
        {"Page Down", "PgDn"}, {"Insert", "Ins"}, {"Delete", "Del"}, {"Enter", "Ent"}};
    for (const Binding binding : Of(action))
    {
        if (binding == NO_BINDING)
        {
            continue;
        }
        const std::string name = BindingName(binding);
        for (const auto &[full, brief] : SHORT)
        {
            if (name == full)
            {
                return brief;
            }
        }
        return name;
    }
    return "-";
}

std::string BindingName(const Binding binding)
{
    if (binding >= MOUSE_BINDING && binding < MOUSE_BINDING + static_cast<Binding>(input::MouseButton::Count))
    {
        return MOUSE_NAMES[binding - MOUSE_BINDING];
    }
    if (binding > 0 && binding < static_cast<Binding>(K::Count))
    {
        return KEY_NAMES[binding - 1];
    }
    return "";
}

Binding BindingFromName(const std::string &name)
{
    for (int i = 0; i < static_cast<int>(input::MouseButton::Count); ++i)
    {
        if (name == MOUSE_NAMES[i])
        {
            return MOUSE_BINDING + i;
        }
    }
    for (int i = 1; i < static_cast<int>(K::Count); ++i)
    {
        if (name == KEY_NAMES[i - 1])
        {
            return i;
        }
    }
    return NO_BINDING;
}

const Char *ActionLabel(const Action action)
{
    return ACTION_LABELS[static_cast<size_t>(action)];
}
} // namespace evo
