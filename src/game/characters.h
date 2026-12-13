#pragma once
#include "platform/types.h"

#include "compiled/warning_off.h"
#include <array>
#include <string>
#include "compiled/warning_on.h"

namespace evo
{
// The models a player can play as. The secret ones stay locked until their code is typed.
enum class CharacterId : UInt8
{
    TROOPER,
    ROBOT,
    KNIGHT,
    ALIEN,
    SKELETON,
    GILLIAN,
    COUNT
};

constexpr int CHARACTER_COUNT = static_cast<int>(CharacterId::COUNT);

struct CharacterInfo
{
    const Char *name;
    const Char *description;
    // The model, resources/characters/<model>.glb, and how tall it stands (pose units).
    const Char *model;
    Float height;
    // Typing this (on the keyboard, outside a text box) unlocks a secret character; nullptr
    // for the ones everyone has from the start.
    const Char *unlockCode;
};

[[nodiscard]]
const CharacterInfo &GetCharacterInfo(CharacterId character);

[[nodiscard]]
inline CharacterId CharacterFromIndex(const int index)
{
    return index >= 0 && index < CHARACTER_COUNT ? static_cast<CharacterId>(index) : CharacterId::TROOPER;
}

// A character for a bot: any of the ones that aren't secret, picked from `seed`.
[[nodiscard]]
CharacterId BotCharacter(UInt32 seed);

// Which secret characters this player has unlocked (kept in the settings).
class CharacterUnlocks
{
  public:
    void Load();
    [[nodiscard]]
    Bool IsUnlocked(CharacterId character) const;
    // Feeds one typed letter in; returns the character it unlocked, or COUNT for none.
    CharacterId Type(Char letter);

  private:
    void Save() const;

    std::array<Bool, CHARACTER_COUNT> unlocked{};
    std::string typed;
};
} // namespace evo
