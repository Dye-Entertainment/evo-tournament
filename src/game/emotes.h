#pragma once
#include "game/math_util.h"

namespace evo
{
// Things a player can act out. Moving, jumping, firing or throwing cancels an emote.
enum class Emote : UInt8
{
    NONE,
    DISCO,
    CHICKEN,
    FLEX,
    LAUGH,
    WAVE,
    PLAY_DEAD,
    COUNT
};

constexpr int EMOTE_COUNT = static_cast<int>(Emote::COUNT);

// How long a player hit by the Dubstep Gun dances before going off.
constexpr Float DANCE_SECONDS = 2.4f;

[[nodiscard]]
inline const Char *EmoteName(const Emote emote)
{
    switch (emote)
    {
    case Emote::DISCO:
        return "Disco";
    case Emote::CHICKEN:
        return "Chicken";
    case Emote::FLEX:
        return "Flex";
    case Emote::LAUGH:
        return "Point and laugh";
    case Emote::WAVE:
        return "Wave";
    case Emote::PLAY_DEAD:
        return "Play dead";
    default:
        return "";
    }
}

[[nodiscard]]
inline Float EmoteDuration(const Emote emote)
{
    switch (emote)
    {
    case Emote::PLAY_DEAD:
        return 4.5f;
    case Emote::WAVE:
        return 2.4f;
    case Emote::NONE:
    case Emote::COUNT:
        return 0.0f;
    default:
        return 3.4f;
    }
}
} // namespace evo
