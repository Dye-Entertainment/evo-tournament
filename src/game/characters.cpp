#include "game/characters.h"

#include "math/random.h"
#include "platform_bridge.h"

#include "compiled/warning_off.h"
#include <cctype>
#include <cstring>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
constexpr CharacterInfo CHARACTERS[CHARACTER_COUNT] = {
    {"TROOPER", "Camo plates, sealed helmet, standard issue everything. Been to worse places than this.", "trooper", 2.0f,
     nullptr},
    {"BOLT", "Federal blue armour and a visor that never blinks. All trigger finger.", "bolt", 2.0f, nullptr},
    {"SIR CLANK", "Scorched black plating, a crested helmet and no manners whatsoever.", "sirclank", 2.05f, nullptr},
    {"ZORP", "Something green is wearing borrowed armour. Came for the tournament, stayed for the frags.", "zorp", 2.0f,
     nullptr},
    {"RATTLES", "More machine than skeleton, more skeleton than anyone would like. Thin and hard to hit.", "rattles", 1.95f, nullptr},
    {"GILLIAN", "A secret challenger from the character designer.", "gillian", 1.87f, "gillian"},
};
// How many letters the unlock codes can have, at most.
constexpr size_t MAX_TYPED = 24;

std::string SettingKey(const CharacterId character)
{
    return "unlocked_" + std::to_string(static_cast<int>(character));
}
} // namespace

const CharacterInfo &GetCharacterInfo(const CharacterId character)
{
    return CHARACTERS[static_cast<size_t>(CharacterFromIndex(static_cast<int>(character)))];
}

CharacterId BotCharacter(const UInt32 seed)
{
    int regular = 0;
    for (const CharacterInfo &info : CHARACTERS)
    {
        regular += info.unlockCode == nullptr ? 1 : 0;
    }
    int pick = static_cast<int>(math::GetHash(seed) % static_cast<UInt32>(regular));
    for (int i = 0; i < CHARACTER_COUNT; ++i)
    {
        if (CHARACTERS[i].unlockCode == nullptr && pick-- == 0)
        {
            return static_cast<CharacterId>(i);
        }
    }
    return CharacterId::TROOPER;
}

void CharacterUnlocks::Load()
{
    for (int i = 0; i < CHARACTER_COUNT; ++i)
    {
        const auto character = static_cast<CharacterId>(i);
        unlocked[static_cast<size_t>(i)] = CHARACTERS[i].unlockCode == nullptr ||
                                           bridge::LoadSetting(SettingKey(character), "0") == "1";
    }
}

void CharacterUnlocks::Save() const
{
    for (int i = 0; i < CHARACTER_COUNT; ++i)
    {
        if (CHARACTERS[i].unlockCode != nullptr)
        {
            bridge::SaveSetting(SettingKey(static_cast<CharacterId>(i)), unlocked[static_cast<size_t>(i)] ? "1" : "0");
        }
    }
}

Bool CharacterUnlocks::IsUnlocked(const CharacterId character) const
{
    return unlocked[static_cast<size_t>(CharacterFromIndex(static_cast<int>(character)))];
}

CharacterId CharacterUnlocks::Type(const Char letter)
{
    typed.push_back(static_cast<Char>(std::tolower(static_cast<unsigned char>(letter))));
    if (typed.size() > MAX_TYPED)
    {
        typed.erase(0, typed.size() - MAX_TYPED);
    }
    for (int i = 0; i < CHARACTER_COUNT; ++i)
    {
        const Char *code = CHARACTERS[i].unlockCode;
        if (code == nullptr || unlocked[static_cast<size_t>(i)])
        {
            continue;
        }
        const size_t length = std::strlen(code);
        if (typed.size() >= length && typed.compare(typed.size() - length, length, code) == 0)
        {
            unlocked[static_cast<size_t>(i)] = true;
            typed.clear();
            Save();
            return static_cast<CharacterId>(i);
        }
    }
    return CharacterId::COUNT;
}
} // namespace evo
