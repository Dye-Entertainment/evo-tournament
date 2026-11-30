#pragma once
#include "platform/types.h"

#include "compiled/warning_off.h"
#include <array>
#include <string>
#include "compiled/warning_on.h"

namespace evo
{
// What the player can rebind. Esc (the menu) stays fixed.
enum class Action : UInt8
{
    FORWARD,
    BACK,
    LEFT,
    RIGHT,
    JUMP,
    DODGE,
    SPRINT,
    FIRE,
    RELOAD,
    MELEE,
    GRENADE,
    MINE,
    LAST_WEAPON,
    SCOREBOARD,
    WEAPON_1,
    WEAPON_2,
    WEAPON_3,
    WEAPON_4,
    WEAPON_5,
    WEAPON_6,
    WEAPON_7,
    WEAPON_8,
    WEAPON_9,
    WEAPON_0,
    EMOTE_RANDOM,
    EMOTE_1,
    EMOTE_2,
    EMOTE_3,
    EMOTE_4,
    EMOTE_5,
    EMOTE_6,
    COUNT
};

constexpr int ACTION_COUNT = static_cast<int>(Action::COUNT);
// Each action takes up to two inputs.
constexpr int BINDING_SLOTS = 2;

// An input: 0 for none, a keyboard key (input::KeyboardKey value), or a mouse button
// (MOUSE_BINDING + input::MouseButton value).
using Binding = Int32;
constexpr Binding NO_BINDING = 0;
constexpr Binding MOUSE_BINDING = 1000;

struct Bindings
{
    std::array<std::array<Binding, BINDING_SLOTS>, ACTION_COUNT> keys{};

    [[nodiscard]]
    static Bindings Defaults();
    // Loads from / saves to the settings (keys "bind_<action>"), falling back to the defaults.
    [[nodiscard]]
    static Bindings Load();
    void Save() const;

    // Binds `input` to `action` in `slot`, taking it off any other action it was on (except that
    // Dodge and the Maw's Sprint may share one: they're never usable at the same time).
    void Assign(Action action, int slot, Binding input);
    [[nodiscard]]
    const std::array<Binding, BINDING_SLOTS> &Of(Action action) const
    {
        return keys[static_cast<size_t>(action)];
    }
    // The first input bound to `action`, for hints ("R RELOAD"), or "-" when there is none.
    [[nodiscard]]
    std::string Hint(Action action) const;
};

// A readable name ("W", "Left Shift", "Mouse Right"), also used to store bindings; "" for none.
[[nodiscard]]
std::string BindingName(Binding binding);
// The inverse of BindingName; NO_BINDING if the name is unknown.
[[nodiscard]]
Binding BindingFromName(const std::string &name);
// What the action is called in the Controls list.
[[nodiscard]]
const Char *ActionLabel(Action action);
} // namespace evo
