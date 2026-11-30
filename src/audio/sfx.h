#pragma once
#include "audio/audio_backend.h"
#include "game/math_util.h"

#include "compiled/warning_off.h"
#include <array>
#include "compiled/warning_on.h"

namespace evo
{
enum class Sound : UInt8
{
    RIFLE,
    NOVA_FIRE,
    EXPLOSION,
    RAIL,
    JUMP,
    LAND,
    PAD,
    DODGE,
    PICKUP_HEALTH,
    PICKUP_ARMOR,
    PICKUP_WEAPON,
    PICKUP_AMMO,
    HIT,
    HURT,
    DEATH,
    FRAG,
    SPAWN,
    MATCH_END,
    EMPTY,
    SWITCH,
    SCATTER,
    DUBSTEP_FIRE,
    RIPPER,
    BOUNCE,
    THROW,
    MINE_ARM,
    RICOCHET,
    GROWL,
    CHOMP,
    SPIKES,
    SIZZLE,
    WUB,
    DROP,
    DISCO,
    CLUCK,
    AIRHORN,
    LAUGH,
    WHISTLE,
    TROMBONE,
    CRICKET,
    GRAV_FIRE,
    FLOAT_UP,
    SLAM,
    SHRINK,
    SWAP,
    SINGULARITY,
    FREEZE,
    SHATTER,
    CLUCK_FIRE,
    SWING,
    SLASH,
    SQUISH,
    TELEPORT,
    BUZZ,
    ANVIL,
    WHISTLE_FALL,
    STRIKE,
    BOWL,
    POLYMORPH,
    GATE,
    POOF,
    CHARGE,
    ZAP,
    HISS,
    THUMP,
    BOING,
    THUNDER,
    POWERUP,
    GULP,
    CRATE,
    PEEL_FIRE,
    SLIP,
    VOMIT,
    GROAN,
    SCREAM,
    PROBE,
    ROCKET,
    FIREWORKS,
    PUMP,
    POP,
    SABER,
    COUNT
};

class Sfx final
{
  public:
    ~Sfx();
    Bool Initialize();
    void Play(Sound sound, Float volume = 1.0f, Float pan = 0.0f);
    void PlayAt(Sound sound, const FVec3 &position, Float volume = 1.0f);
    void SetListener(const FVec3 &position, Float yaw);
    void SetMasterVolume(Float volume);
    [[nodiscard]]
    Bool AllSoundsLoaded() const;

  private:
    std::array<audio::SoundPoolId, static_cast<size_t>(Sound::COUNT)> pools{};
    Bool ownsAudioManager = false;
    math::Random random;
};
} // namespace evo
