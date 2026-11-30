#include "game/game_scene.h"
#include "game/player_pose.h"

#include "compiled/warning_off.h"
#include <cstdlib>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
struct Part
{
    FVec3 offset;
    FVec3 size;
    FVec3 color;
    Float emissive;
    MeshShape shape;
};

const FVec3 GUNMETAL{0.20f, 0.22f, 0.26f};
const FVec3 DARK{0.10f, 0.10f, 0.12f};

std::vector<Part> WeaponParts(const WeaponId weapon)
{
    const FVec3 color = GetWeaponDef(weapon).color;
    switch (weapon)
    {
    case WeaponId::NOVA:
        return {
            {{0.0f, 0.0f, 0.0f},
             {0.13f, 0.12f, 0.36f},
             {0.32f, 0.20f, 0.14f},
             0.0f,
             MeshShape::CUBE},
            {{0.0f, 0.0f, 0.21f}, {0.15f, 0.15f, 0.15f}, color, 1.0f, MeshShape::SPHERE},
            {{0.08f, 0.03f, -0.05f}, {0.04f, 0.07f, 0.22f}, color * 0.7f, 0.6f, MeshShape::CUBE},
            {{-0.08f, 0.03f, -0.05f}, {0.04f, 0.07f, 0.22f}, color * 0.7f, 0.6f, MeshShape::CUBE},
            {{0.0f, -0.09f, -0.08f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::SCATTER:
        return {
            {{0.0f, 0.0f, -0.04f}, {0.12f, 0.1f, 0.3f}, {0.30f, 0.22f, 0.14f}, 0.0f, MeshShape::CUBE},
            {{0.032f, 0.02f, 0.2f}, {0.045f, 0.045f, 0.42f}, GUNMETAL, 0.0f, MeshShape::CUBE},
            {{-0.032f, 0.02f, 0.2f}, {0.045f, 0.045f, 0.42f}, GUNMETAL, 0.0f, MeshShape::CUBE},
            {{0.0f, -0.035f, 0.17f}, {0.09f, 0.055f, 0.15f}, color * 0.8f, 0.5f, MeshShape::CUBE},
            {{0.0f, 0.058f, -0.02f}, {0.02f, 0.012f, 0.26f}, color, 1.0f, MeshShape::CUBE},
            {{0.0f, -0.09f, -0.12f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::DUBSTEP:
        // A boombox with a big speaker cone on the front and equalizer bars on top.
        return {
            {{0.0f, 0.0f, -0.04f}, {0.17f, 0.14f, 0.3f}, {0.16f, 0.08f, 0.2f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.13f}, {0.21f, 0.21f, 0.05f}, DARK, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.16f}, {0.19f, 0.19f, 0.03f}, color, 1.0f, MeshShape::SPHERE},
            {{0.0f, 0.0f, 0.168f}, {0.15f, 0.15f, 0.03f}, {0.06f, 0.06f, 0.07f}, 0.0f, MeshShape::SPHERE},
            {{0.0f, 0.0f, 0.18f}, {0.055f, 0.055f, 0.04f}, color, 1.0f, MeshShape::SPHERE},
            {{-0.054f, 0.085f, -0.04f}, {0.025f, 0.03f, 0.025f}, {1.0f, 0.2f, 0.8f}, 1.0f, MeshShape::CUBE},
            {{-0.018f, 0.1f, -0.04f}, {0.025f, 0.06f, 0.025f}, {0.2f, 0.9f, 1.0f}, 1.0f, MeshShape::CUBE},
            {{0.018f, 0.092f, -0.04f}, {0.025f, 0.045f, 0.025f}, {1.0f, 0.85f, 0.15f}, 1.0f, MeshShape::CUBE},
            {{0.054f, 0.105f, -0.04f}, {0.025f, 0.07f, 0.025f}, color, 1.0f, MeshShape::CUBE},
            {{0.0f, -0.11f, -0.11f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::PEEL:
        // A stubby banana-yellow mortar with brown bands, a banana poking out of the muzzle and
        // its peel flopping over the rim.
        return {
            {{0.0f, 0.0f, 0.0f}, {0.15f, 0.15f, 0.42f}, {0.95f, 0.8f, 0.16f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.2f}, {0.19f, 0.19f, 0.06f}, {0.95f, 0.8f, 0.16f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, -0.12f}, {0.155f, 0.155f, 0.035f}, {0.35f, 0.22f, 0.08f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.08f}, {0.155f, 0.155f, 0.035f}, {0.35f, 0.22f, 0.08f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.02f, 0.27f}, {0.07f, 0.07f, 0.16f}, {1.0f, 0.95f, 0.7f}, 0.3f, MeshShape::SPHERE},
            {{0.0f, 0.02f, 0.35f}, {0.025f, 0.025f, 0.03f}, {0.3f, 0.2f, 0.05f}, 0.0f, MeshShape::CUBE},
            {{0.085f, -0.04f, 0.23f}, {0.03f, 0.12f, 0.05f}, color, 0.4f, MeshShape::CUBE},
            {{-0.085f, -0.04f, 0.23f}, {0.03f, 0.12f, 0.05f}, color, 0.4f, MeshShape::CUBE},
            {{0.0f, -0.1f, 0.23f}, {0.06f, 0.09f, 0.03f}, color, 0.4f, MeshShape::CUBE},
            {{0.0f, -0.12f, -0.1f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::CRICKET:
        // A comically small silver pistol with a glowing bulb for a barrel.
        return {
            {{0.0f, 0.0f, 0.0f}, {0.045f, 0.05f, 0.13f}, {0.78f, 0.8f, 0.86f}, 0.1f, MeshShape::CUBE},
            {{0.0f, 0.005f, 0.085f}, {0.05f, 0.05f, 0.05f}, color, 1.0f, MeshShape::SPHERE},
            {{0.0f, 0.033f, -0.01f}, {0.012f, 0.012f, 0.09f}, color, 1.0f, MeshShape::CUBE},
            {{0.0f, -0.045f, -0.03f}, {0.03f, 0.06f, 0.035f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::GRAV:
        // A stubby emitter with three floating rings around a glowing core.
        return {
            {{0.0f, 0.0f, -0.06f}, {0.1f, 0.1f, 0.26f}, {0.2f, 0.16f, 0.28f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.14f}, {0.11f, 0.11f, 0.11f}, color, 1.0f, MeshShape::SPHERE},
            {{0.0f, 0.0f, 0.07f}, {0.2f, 0.2f, 0.02f}, color * 0.6f, 0.7f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.12f}, {0.16f, 0.16f, 0.02f}, color * 0.7f, 0.8f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.17f}, {0.12f, 0.12f, 0.02f}, color * 0.8f, 0.9f, MeshShape::CUBE},
            {{0.0f, -0.09f, -0.12f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::SHRINK:
        // A retro ray gun: round body, thin barrel, a dish at the end.
        return {
            {{0.0f, 0.0f, -0.04f}, {0.13f, 0.13f, 0.2f}, {0.85f, 0.85f, 0.9f}, 0.1f, MeshShape::SPHERE},
            {{0.0f, 0.0f, 0.1f}, {0.025f, 0.025f, 0.2f}, GUNMETAL, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.21f}, {0.12f, 0.12f, 0.025f}, color, 1.0f, MeshShape::SPHERE},
            {{0.0f, 0.07f, -0.04f}, {0.04f, 0.04f, 0.04f}, color, 1.0f, MeshShape::SPHERE},
            {{0.0f, -0.09f, -0.08f}, {0.05f, 0.11f, 0.07f}, {0.6f, 0.2f, 0.5f}, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::SWAP:
        // Two arrows chasing each other around a barrel.
        return {
            {{0.0f, 0.0f, 0.0f}, {0.08f, 0.09f, 0.34f}, {0.14f, 0.22f, 0.22f}, 0.0f, MeshShape::CUBE},
            {{0.06f, 0.04f, 0.06f}, {0.025f, 0.025f, 0.24f}, color, 1.0f, MeshShape::CUBE},
            {{-0.06f, -0.02f, 0.06f}, {0.025f, 0.025f, 0.24f}, {1.0f, 0.5f, 0.3f}, 1.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.2f}, {0.09f, 0.09f, 0.04f}, color, 1.0f, MeshShape::SPHERE},
            {{0.0f, -0.09f, -0.1f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::SINGULARITY:
        // A heavy launcher holding a black sphere ringed with blue light.
        return {
            {{0.0f, 0.0f, -0.06f}, {0.15f, 0.13f, 0.3f}, {0.12f, 0.12f, 0.18f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.02f, 0.15f}, {0.17f, 0.17f, 0.17f}, {0.02f, 0.02f, 0.03f}, 0.0f, MeshShape::SPHERE},
            {{0.0f, 0.02f, 0.15f}, {0.24f, 0.02f, 0.24f}, color, 1.0f, MeshShape::SPHERE},
            {{0.08f, 0.06f, -0.06f}, {0.03f, 0.03f, 0.22f}, color * 0.7f, 0.6f, MeshShape::CUBE},
            {{0.0f, -0.1f, -0.14f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::FREEZE:
        // A frosty canister feeding an icy nozzle.
        return {
            {{0.0f, 0.0f, -0.02f}, {0.08f, 0.08f, 0.36f}, {0.7f, 0.82f, 0.9f}, 0.1f, MeshShape::CUBE},
            {{0.0f, 0.07f, -0.06f}, {0.09f, 0.09f, 0.18f}, color, 0.6f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.2f}, {0.06f, 0.06f, 0.09f}, {0.9f, 0.97f, 1.0f}, 1.0f, MeshShape::CUBE},
            {{0.0f, -0.09f, -0.12f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::CLUCKER:
        // A wooden crate launcher with a chicken peeking out of the barrel.
        return {
            {{0.0f, 0.0f, -0.04f}, {0.15f, 0.15f, 0.32f}, {0.55f, 0.38f, 0.2f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.02f, 0.14f}, {0.1f, 0.1f, 0.1f}, {0.97f, 0.95f, 0.9f}, 0.15f, MeshShape::SPHERE},
            {{0.0f, 0.08f, 0.16f}, {0.03f, 0.04f, 0.05f}, {0.95f, 0.15f, 0.12f}, 0.4f, MeshShape::CUBE},
            {{0.0f, 0.02f, 0.2f}, {0.03f, 0.025f, 0.04f}, {1.0f, 0.7f, 0.1f}, 0.4f, MeshShape::CUBE},
            {{0.0f, -0.1f, -0.12f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::BEES:
        // A beehive on a stock, bees crawling round the entrance.
        return {
            {{0.0f, -0.02f, -0.1f}, {0.07f, 0.08f, 0.26f}, {0.4f, 0.26f, 0.12f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.03f, 0.1f}, {0.2f, 0.22f, 0.24f}, color, 0.25f, MeshShape::SPHERE},
            {{0.0f, 0.07f, 0.1f}, {0.21f, 0.025f, 0.22f}, {0.45f, 0.3f, 0.08f}, 0.0f, MeshShape::SPHERE},
            {{0.0f, -0.01f, 0.1f}, {0.215f, 0.025f, 0.23f}, {0.45f, 0.3f, 0.08f}, 0.0f, MeshShape::SPHERE},
            {{0.0f, 0.02f, 0.22f}, {0.06f, 0.06f, 0.02f}, DARK, 0.0f, MeshShape::SPHERE},
            {{0.05f, 0.09f, 0.18f}, {0.03f, 0.02f, 0.04f}, {1.0f, 0.85f, 0.1f}, 0.8f, MeshShape::SPHERE},
            {{-0.06f, 0.06f, 0.2f}, {0.03f, 0.02f, 0.04f}, {1.0f, 0.85f, 0.1f}, 0.8f, MeshShape::SPHERE},
            {{0.0f, -0.1f, -0.14f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::ANVIL:
        // A remote with a big red button and a little anvil glued on top.
        return {
            {{0.0f, 0.0f, 0.0f}, {0.1f, 0.06f, 0.3f}, {0.85f, 0.82f, 0.75f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.045f, 0.06f}, {0.06f, 0.03f, 0.06f}, {1.0f, 0.15f, 0.1f}, 1.0f, MeshShape::SPHERE},
            {{0.0f, 0.065f, -0.06f}, {0.08f, 0.03f, 0.05f}, color * 0.5f, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.09f, -0.06f}, {0.12f, 0.025f, 0.05f}, color * 0.5f, 0.0f, MeshShape::CUBE},
            {{0.03f, 0.08f, 0.15f}, {0.01f, 0.14f, 0.01f}, GUNMETAL, 0.0f, MeshShape::CUBE},
            {{0.03f, 0.15f, 0.15f}, {0.025f, 0.025f, 0.025f}, {1.0f, 0.3f, 0.2f}, 1.0f, MeshShape::SPHERE},
        };
    case WeaponId::POLYMORPH:
        // A ray gun with a rubber chicken for a barrel.
        return {
            {{0.0f, 0.0f, -0.06f}, {0.1f, 0.11f, 0.2f}, {0.25f, 0.6f, 0.9f}, 0.1f, MeshShape::CUBE},
            {{0.0f, 0.01f, 0.1f}, {0.08f, 0.08f, 0.22f}, {1.0f, 0.9f, 0.3f}, 0.15f, MeshShape::SPHERE},
            {{0.0f, 0.05f, 0.22f}, {0.06f, 0.07f, 0.06f}, {1.0f, 0.9f, 0.3f}, 0.15f, MeshShape::SPHERE},
            {{0.0f, 0.04f, 0.26f}, {0.03f, 0.02f, 0.04f}, color, 0.6f, MeshShape::CUBE},
            {{0.0f, 0.09f, 0.22f}, {0.015f, 0.04f, 0.04f}, {1.0f, 0.15f, 0.1f}, 0.5f, MeshShape::CUBE},
            {{0.0f, -0.09f, -0.12f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::GAZE:
        // A Gazer on a stick: the bloodshot eyeball is the barrel, tentacles dangling under it.
        return {
            {{0.0f, -0.02f, -0.12f}, {0.07f, 0.08f, 0.24f}, {0.4f, 0.1f, 0.18f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.02f, 0.1f}, {0.26f, 0.26f, 0.26f}, {0.93f, 0.88f, 0.85f}, 0.15f, MeshShape::SPHERE},
            {{0.0f, 0.02f, 0.225f}, {0.14f, 0.14f, 0.04f}, color, 0.8f, MeshShape::SPHERE},
            {{0.0f, 0.02f, 0.24f}, {0.06f, 0.06f, 0.02f}, {0.01f, 0.01f, 0.01f}, 0.0f, MeshShape::SPHERE},
            {{0.0f, 0.13f, 0.08f}, {0.27f, 0.07f, 0.24f}, {0.45f, 0.12f, 0.2f}, 0.0f, MeshShape::SPHERE},
            {{0.05f, -0.15f, 0.08f}, {0.025f, 0.12f, 0.025f}, {0.4f, 0.1f, 0.18f}, 0.0f, MeshShape::CUBE},
            {{-0.05f, -0.16f, 0.12f}, {0.025f, 0.14f, 0.025f}, {0.4f, 0.1f, 0.18f}, 0.0f, MeshShape::CUBE},
            {{0.0f, -0.17f, 0.04f}, {0.025f, 0.12f, 0.025f}, {0.4f, 0.1f, 0.18f}, 0.0f, MeshShape::CUBE},
            {{0.0f, -0.1f, -0.16f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::BUDDY:
        // A Boomer with a handle: angry eyes, a red band, a lit fuse and little feet.
        return {
            {{0.0f, 0.02f, 0.04f}, {0.3f, 0.28f, 0.3f}, {0.1f, 0.1f, 0.12f}, 0.0f, MeshShape::SPHERE},
            {{0.0f, 0.02f, 0.04f}, {0.31f, 0.05f, 0.31f}, {0.9f, 0.15f, 0.1f}, 0.3f, MeshShape::SPHERE},
            {{0.05f, 0.06f, 0.17f}, {0.05f, 0.05f, 0.03f}, {1.0f, 0.95f, 0.3f}, 1.0f, MeshShape::SPHERE},
            {{-0.05f, 0.06f, 0.17f}, {0.05f, 0.05f, 0.03f}, {1.0f, 0.95f, 0.3f}, 1.0f, MeshShape::SPHERE},
            {{0.0f, -0.03f, 0.18f}, {0.09f, 0.02f, 0.02f}, {1.0f, 0.95f, 0.85f}, 0.6f, MeshShape::CUBE},
            {{0.0f, 0.2f, 0.02f}, {0.02f, 0.1f, 0.02f}, {0.6f, 0.5f, 0.35f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.26f, 0.02f}, {0.04f, 0.04f, 0.04f}, color, 1.0f, MeshShape::SPHERE},
            {{0.06f, -0.14f, 0.1f}, {0.05f, 0.04f, 0.08f}, {0.05f, 0.05f, 0.06f}, 0.0f, MeshShape::CUBE},
            {{-0.06f, -0.14f, 0.1f}, {0.05f, 0.04f, 0.08f}, {0.05f, 0.05f, 0.06f}, 0.0f, MeshShape::CUBE},
            {{0.0f, -0.12f, -0.14f}, {0.05f, 0.12f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::JELLY:
        // A little Thumper on a grip: a wobbly green cube with googly eyes and a wide mouth.
        return {
            {{0.0f, 0.03f, 0.06f}, {0.3f, 0.28f, 0.3f}, {0.25f, 0.75f, 0.25f}, 0.3f, MeshShape::CUBE},
            {{0.03f, 0.0f, 0.02f}, {0.09f, 0.07f, 0.08f}, {0.6f, 0.55f, 0.5f}, 0.0f, MeshShape::CUBE},
            {{0.06f, 0.08f, 0.215f}, {0.08f, 0.08f, 0.03f}, {0.97f, 0.97f, 0.95f}, 0.2f, MeshShape::SPHERE},
            {{-0.06f, 0.08f, 0.215f}, {0.08f, 0.08f, 0.03f}, {0.97f, 0.97f, 0.95f}, 0.2f, MeshShape::SPHERE},
            {{0.06f, 0.08f, 0.23f}, {0.035f, 0.035f, 0.02f}, {0.02f, 0.02f, 0.02f}, 0.0f, MeshShape::SPHERE},
            {{-0.06f, 0.08f, 0.23f}, {0.035f, 0.035f, 0.02f}, {0.02f, 0.02f, 0.02f}, 0.0f, MeshShape::SPHERE},
            {{0.0f, -0.04f, 0.215f}, {0.16f, 0.03f, 0.02f}, {0.15f, 0.02f, 0.05f}, 0.0f, MeshShape::CUBE},
            {{0.0f, -0.16f, -0.06f}, {0.05f, 0.12f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::BOWLING:
        // A fat cannon with a bowling ball sitting in the mouth.
        return {
            {{0.0f, 0.0f, -0.02f}, {0.2f, 0.2f, 0.4f}, {0.15f, 0.2f, 0.35f}, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.17f}, {0.24f, 0.24f, 0.08f}, color * 0.6f, 0.5f, MeshShape::CUBE},
            {{0.0f, 0.0f, 0.2f}, {0.2f, 0.2f, 0.2f}, {0.05f, 0.06f, 0.12f}, 0.0f, MeshShape::SPHERE},
            {{0.04f, 0.05f, 0.29f}, {0.03f, 0.03f, 0.03f}, DARK, 0.0f, MeshShape::SPHERE},
            {{-0.04f, 0.05f, 0.29f}, {0.03f, 0.03f, 0.03f}, DARK, 0.0f, MeshShape::SPHERE},
            {{0.0f, -0.13f, -0.12f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    case WeaponId::RAIL:
        return {
            {{0.0f, 0.0f, -0.02f}, {0.06f, 0.08f, 0.56f}, {0.22f, 0.17f, 0.28f}, 0.0f, MeshShape::CUBE},
            {{0.045f, 0.0f, 0.08f}, {0.016f, 0.022f, 0.52f}, color, 1.0f, MeshShape::CUBE},
            {{-0.045f, 0.0f, 0.08f}, {0.016f, 0.022f, 0.52f}, color, 1.0f, MeshShape::CUBE},
            {{0.0f, 0.055f, 0.0f}, {0.025f, 0.025f, 0.36f}, {0.95f, 0.85f, 1.0f}, 1.0f, MeshShape::CUBE},
            {{0.0f, -0.09f, -0.14f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        };
    default:
        return {
            {{0.0f, 0.0f, 0.0f}, {0.07f, 0.09f, 0.42f}, GUNMETAL, 0.0f, MeshShape::CUBE},
            {{0.0f, 0.01f, 0.29f},
             {0.035f, 0.035f, 0.2f},
             {0.12f, 0.12f, 0.14f},
             0.0f,
             MeshShape::CUBE},
            {{0.0f, 0.052f, 0.02f}, {0.03f, 0.015f, 0.32f}, color, 1.0f, MeshShape::CUBE},
            {{0.0f, -0.08f, -0.08f}, {0.05f, 0.1f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
            {{0.0f, -0.06f, 0.1f}, {0.04f, 0.08f, 0.06f}, color * 0.5f, 0.3f, MeshShape::CUBE},
        };
    }
}

// The Rectifier: a chunky purple handle with a glowing guard ring, a long chrome rod, a glowing
// bulb on the end and a red tongue lolling out of the bulb. Parts 6 to 8 are the tongue (DrawProbe
// wags them). Gun space: the tip points along +z.
std::vector<Part> ProbeParts()
{
    const FVec3 color = FinisherColor(FinisherId::RECTIFIER);
    return {
        {{0.0f, -0.1f, -0.13f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
        {{0.0f, 0.0f, -0.07f}, {0.1f, 0.1f, 0.24f}, {0.32f, 0.16f, 0.4f}, 0.0f, MeshShape::CUBE},
        {{0.0f, 0.0f, 0.06f}, {0.17f, 0.17f, 0.035f}, color, 0.9f, MeshShape::SPHERE},
        {{0.0f, 0.0f, 0.23f}, {0.035f, 0.035f, 0.32f}, {0.8f, 0.8f, 0.86f}, 0.15f, MeshShape::CUBE},
        {{0.0f, 0.0f, 0.4f}, {0.085f, 0.085f, 0.1f}, color, 1.0f, MeshShape::SPHERE},
        {{0.0f, 0.058f, -0.07f}, {0.03f, 0.02f, 0.03f}, {0.4f, 1.0f, 0.5f}, 1.0f, MeshShape::SPHERE},
        {{0.0f, -0.03f, 0.48f}, {0.065f, 0.016f, 0.13f}, {0.92f, 0.22f, 0.28f}, 0.15f, MeshShape::CUBE},
        {{0.0f, -0.042f, 0.54f}, {0.066f, 0.04f, 0.045f}, {0.92f, 0.22f, 0.28f}, 0.15f, MeshShape::SPHERE},
        {{0.0f, -0.021f, 0.48f}, {0.01f, 0.004f, 0.11f}, {0.5f, 0.06f, 0.12f}, 0.0f, MeshShape::CUBE},
    };
}

// The air pump: a fat red barrel with a pressure gauge, a plunger rod out of the back and a
// T-handle on it. Parts 4 and 5 are the rod and the handle (DrawPump slides them out). Gun space:
// the barrel's foot points along +z, the handle sticks out along -z.
std::vector<Part> PumpParts()
{
    const FVec3 red{0.85f, 0.16f, 0.12f};
    return {
        {{0.0f, 0.0f, 0.0f}, {0.15f, 0.15f, 0.52f}, red, 0.05f, MeshShape::CUBE},
        {{0.0f, 0.0f, 0.27f}, {0.26f, 0.06f, 0.06f}, DARK, 0.0f, MeshShape::CUBE},
        {{0.085f, 0.0f, 0.08f}, {0.03f, 0.09f, 0.09f}, {0.95f, 0.95f, 0.9f}, 0.3f, MeshShape::SPHERE},
        {{0.0f, 0.0f, -0.27f}, {0.17f, 0.17f, 0.04f}, DARK, 0.0f, MeshShape::CUBE},
        {{0.0f, 0.0f, -0.33f}, {0.03f, 0.03f, 0.14f}, {0.8f, 0.8f, 0.86f}, 0.15f, MeshShape::CUBE},
        {{0.0f, 0.0f, -0.41f}, {0.32f, 0.05f, 0.05f}, {0.15f, 0.15f, 0.18f}, 0.0f, MeshShape::CUBE},
    };
}

// The Maw's head (the Maw power-up's pickup icon): long snout, rows of teeth, yellow eyes, flicking tongue.
std::vector<Part> MawHeadParts()
{
    return {
        {{0.0f, 0.0f, -0.1f}, {0.14f, 0.13f, 0.22f}, {0.55f, 0.12f, 0.28f}, 0.0f, MeshShape::CUBE},
        {{0.0f, 0.035f, 0.1f}, {0.15f, 0.07f, 0.32f}, {0.6f, 0.14f, 0.3f}, 0.0f, MeshShape::CUBE},
        {{0.0f, -0.05f, 0.09f}, {0.13f, 0.05f, 0.3f}, {0.5f, 0.1f, 0.25f}, 0.0f, MeshShape::CUBE},
        {{0.0f, -0.005f, 0.1f}, {0.13f, 0.03f, 0.3f}, {0.15f, 0.02f, 0.06f}, 0.0f, MeshShape::CUBE},
        {{0.05f, 0.0f, 0.12f}, {0.02f, 0.035f, 0.26f}, {1.0f, 0.97f, 0.9f}, 0.3f, MeshShape::CUBE},
        {{-0.05f, 0.0f, 0.12f}, {0.02f, 0.035f, 0.26f}, {1.0f, 0.97f, 0.9f}, 0.3f, MeshShape::CUBE},
        {{0.06f, 0.08f, 0.0f}, {0.04f, 0.04f, 0.05f}, {1.0f, 0.85f, 0.1f}, 1.0f, MeshShape::SPHERE},
        {{-0.06f, 0.08f, 0.0f}, {0.04f, 0.04f, 0.05f}, {1.0f, 0.85f, 0.1f}, 1.0f, MeshShape::SPHERE},
        {{0.0f, -0.01f, 0.3f}, {0.02f, 0.01f, 0.1f}, {1.0f, 0.2f, 0.3f}, 0.5f, MeshShape::CUBE},
        {{0.0f, -0.1f, -0.2f}, {0.05f, 0.11f, 0.07f}, DARK, 0.0f, MeshShape::CUBE},
    };
}

// How each gun reloads in first person. MAGAZINE: the old one drops out, a new one goes in.
// ROUNDS: rounds pushed in one by one. CELL: the hand pulls the old cell, slots a new one and it
// glows up. FEED: the gun tips up and the hand drops fresh ammo in the muzzle.
enum class ReloadStyle : UInt8
{
    MAGAZINE,
    ROUNDS,
    CELL,
    FEED
};

struct ReloadLook
{
    ReloadStyle style = ReloadStyle::MAGAZINE;
    // Where the ammo goes on the gun, and the direction it comes in from (gun space).
    FVec3 slot;
    FVec3 from;
    // The ammo itself.
    FVec3 size;
    FVec3 color;
    Float emissive = 0.0f;
    MeshShape shape = MeshShape::CUBE;
    // Gun parts (bit per WeaponParts index) that are the ammo: hidden until the new ammo is in.
    UInt32 hidden = 0;
    int rounds = 1;
    // How the gun is held meanwhile: muzzle tipped up, and turned to show its side.
    Float pitch = 0.0f;
    Float yaw = 0.0f;
};

ReloadLook ReloadLookFor(const WeaponId weapon)
{
    const FVec3 color = GetWeaponDef(weapon).color;
    const auto look = [](const ReloadStyle style, const FVec3 &slot, const FVec3 &from, const FVec3 &size,
                         const FVec3 &tint, const Float emissive, const MeshShape shape, const UInt32 hidden,
                         const int rounds, const Float pitch, const Float yaw)
    {
        ReloadLook result;
        result.style = style;
        result.slot = slot;
        result.from = math::GetNormalized(from);
        result.size = size;
        result.color = tint;
        result.emissive = emissive;
        result.shape = shape;
        result.hidden = hidden;
        result.rounds = rounds;
        result.pitch = pitch;
        result.yaw = yaw;
        return result;
    };
    using S = ReloadStyle;
    const MeshShape CUBE = MeshShape::CUBE;
    const MeshShape BALL = MeshShape::SPHERE;
    switch (weapon)
    {
    case WeaponId::NOVA:
        return look(S::ROUNDS, {0.0f, 0.03f, -0.17f}, {0.0f, 0.4f, -1.0f}, {0.06f, 0.06f, 0.06f}, color, 1.0f, BALL, 0, 3,
                    0.3f, 0.2f);
    case WeaponId::RAIL:
        return look(S::CELL, {0.0f, 0.055f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.025f, 0.025f, 0.36f}, {0.95f, 0.85f, 1.0f},
                    1.0f, CUBE, 1U << 3, 1, 0.1f, 0.3f);
    case WeaponId::SCATTER:
        return look(S::ROUNDS, {0.0f, 0.02f, 0.0f}, {0.0f, 1.0f, -0.6f}, {0.035f, 0.035f, 0.08f}, {0.85f, 0.15f, 0.1f},
                    0.2f, CUBE, 0, 2, 0.45f, 0.15f);
    case WeaponId::DUBSTEP:
        // A fresh mixtape in the side.
        return look(S::MAGAZINE, {0.095f, 0.0f, -0.04f}, {1.0f, 0.0f, 0.0f}, {0.02f, 0.08f, 0.12f}, color * 0.6f, 0.6f,
                    CUBE, 0, 1, 0.0f, -0.45f);
    case WeaponId::PEEL:
        return look(S::FEED, {0.0f, 0.02f, 0.27f}, {0.0f, 1.0f, 0.2f}, {0.07f, 0.07f, 0.16f}, {1.0f, 0.95f, 0.7f}, 0.3f,
                    BALL, (1U << 4) | (1U << 5), 1, 0.7f, 0.0f);
    case WeaponId::CRICKET:
        return look(S::CELL, {0.0f, 0.005f, 0.085f}, {0.0f, 1.0f, 0.0f}, {0.05f, 0.05f, 0.05f}, color, 1.0f, BALL,
                    1U << 1, 1, 0.2f, 0.3f);
    case WeaponId::GRAV:
        return look(S::CELL, {0.0f, 0.0f, 0.14f}, {0.0f, 1.0f, 0.3f}, {0.11f, 0.11f, 0.11f}, color, 1.0f, BALL, 1U << 1,
                    1, 0.3f, 0.0f);
    case WeaponId::SHRINK:
        return look(S::CELL, {0.0f, 0.07f, -0.04f}, {0.0f, 1.0f, 0.0f}, {0.04f, 0.04f, 0.04f}, color, 1.0f, BALL,
                    1U << 3, 1, 0.1f, 0.3f);
    case WeaponId::SWAP:
        return look(S::MAGAZINE, {0.0f, -0.07f, 0.04f}, {0.0f, -1.0f, 0.0f}, {0.05f, 0.06f, 0.1f}, color, 0.8f, CUBE, 0,
                    1, -0.1f, 0.3f);
    case WeaponId::SINGULARITY:
        return look(S::FEED, {0.0f, 0.02f, 0.15f}, {0.0f, 1.0f, 0.3f}, {0.17f, 0.17f, 0.17f}, {0.02f, 0.02f, 0.03f},
                    0.0f, BALL, (1U << 1) | (1U << 2), 1, 0.5f, 0.0f);
    case WeaponId::FREEZE:
        return look(S::MAGAZINE, {0.0f, 0.07f, -0.06f}, {0.0f, 1.0f, 0.0f}, {0.09f, 0.09f, 0.18f}, color, 0.6f, CUBE,
                    1U << 1, 1, -0.1f, 0.3f);
    case WeaponId::CLUCKER:
        return look(S::FEED, {0.0f, 0.02f, 0.14f}, {0.0f, 1.0f, 0.3f}, {0.1f, 0.1f, 0.1f}, {0.97f, 0.95f, 0.9f}, 0.15f,
                    BALL, (1U << 1) | (1U << 2) | (1U << 3), 1, 0.6f, 0.0f);
    case WeaponId::BEES:
        return look(S::ROUNDS, {0.0f, 0.02f, 0.22f}, {0.0f, 0.6f, 1.0f}, {0.03f, 0.02f, 0.04f}, {1.0f, 0.85f, 0.1f}, 0.8f,
                    BALL, 0, 3, 0.3f, 0.0f);
    case WeaponId::ANVIL:
        return look(S::FEED, {0.0f, 0.075f, -0.06f}, {0.0f, 1.0f, 0.0f}, {0.12f, 0.05f, 0.05f}, color * 0.5f, 0.0f, CUBE,
                    (1U << 2) | (1U << 3), 1, 0.2f, 0.3f);
    case WeaponId::POLYMORPH:
        return look(S::CELL, {-0.06f, 0.0f, -0.06f}, {-1.0f, 0.0f, 0.0f}, {0.03f, 0.06f, 0.12f}, color, 0.8f, CUBE, 0, 1,
                    0.0f, 0.35f);
    case WeaponId::BOWLING:
        return look(S::FEED, {0.0f, 0.0f, 0.2f}, {0.0f, 1.0f, 0.4f}, {0.2f, 0.2f, 0.2f}, {0.05f, 0.06f, 0.12f}, 0.0f,
                    BALL, (1U << 2) | (1U << 3) | (1U << 4), 1, 0.6f, 0.0f);
    case WeaponId::GAZE:
        // A fresh iris rolls into the eye.
        return look(S::CELL, {0.0f, 0.02f, 0.225f}, {0.0f, 0.3f, 1.0f}, {0.14f, 0.14f, 0.04f}, color, 0.8f, BALL,
                    (1U << 2) | (1U << 3), 1, 0.2f, 0.0f);
    case WeaponId::BUDDY:
        // Relighting the fuse.
        return look(S::FEED, {0.0f, 0.26f, 0.02f}, {0.0f, 1.0f, 0.3f}, {0.04f, 0.04f, 0.04f}, color, 1.0f, BALL, 1U << 6,
                    1, 0.1f, 0.0f);
    case WeaponId::JELLY:
        return look(S::ROUNDS, {0.0f, -0.04f, 0.215f}, {0.0f, 0.2f, 1.0f}, {0.07f, 0.07f, 0.07f}, {0.35f, 1.0f, 0.3f},
                    0.5f, BALL, 0, 2, 0.2f, 0.0f);
    default:
        return look(S::MAGAZINE, {0.0f, -0.06f, 0.1f}, {0.0f, -1.0f, 0.0f}, {0.04f, 0.08f, 0.06f}, color * 0.5f, 0.3f,
                    CUBE, 1U << 4, 1, -0.1f, 0.35f);
    }
}

Float SmoothStep(const Float t)
{
    const Float k = math::Clamp(t, 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);
}

Float MuzzleDistance(const WeaponId weapon)
{
    switch (weapon)
    {
    case WeaponId::NOVA:
        return 0.3f;
    case WeaponId::RAIL:
        return 0.36f;
    case WeaponId::SCATTER:
        return 0.42f;
    case WeaponId::DUBSTEP:
        return 0.22f;
    case WeaponId::PEEL:
        return 0.36f;
    case WeaponId::CRICKET:
        return 0.11f;
    case WeaponId::GRAV:
    case WeaponId::SHRINK:
    case WeaponId::SWAP:
        return 0.24f;
    case WeaponId::SINGULARITY:
    case WeaponId::FREEZE:
    case WeaponId::CLUCKER:
    case WeaponId::BEES:
    case WeaponId::POLYMORPH:
        return 0.26f;
    case WeaponId::ANVIL:
        return 0.16f;
    case WeaponId::BOWLING:
        return 0.3f;
    case WeaponId::GAZE:
    case WeaponId::BUDDY:
    case WeaponId::JELLY:
        return 0.24f;
    default:
        return 0.4f;
    }
}
} // namespace

void GameScene::DrawMawHead(const FVec3 &position, const Float yaw, const Float pitch, const Float scale)
{
    const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
    const FVec3 right = RightXZ(yaw);
    const FVec3 up = math::GetCrossProduct(forward, right);
    for (const Part &part : MawHeadParts())
    {
        const FVec3 center =
            position + (right * (part.offset.x * scale) + up * (part.offset.y * scale) +
                        forward * (part.offset.z * scale));
        renderer.DrawShape(part.shape, center, part.size * scale, part.color, part.emissive, yaw, pitch);
    }
}

void GameScene::DrawWeaponModel(
    const WeaponId weapon, const FVec3 &position, const Float yaw, const Float pitch, const Float scale,
    const UInt32 hidden_parts
)
{
    const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
    const FVec3 right = RightXZ(yaw);
    const FVec3 up = math::GetCrossProduct(forward, right);
    UInt32 index = 0;
    for (const Part &part : WeaponParts(weapon))
    {
        const UInt32 here = index++;
        if ((hidden_parts & (1U << here)) != 0)
        {
            continue;
        }
        const FVec3 offset = part.offset;
        const FVec3 center =
            position + (right * (offset.x * scale) + up * (offset.y * scale) + forward * (offset.z * scale));
        renderer.DrawShape(
            part.shape, center, part.size * scale, part.color, part.emissive, yaw, pitch
        );
    }
}

void GameScene::DrawProbe(const FVec3 &position, const Float yaw, const Float pitch, const Float scale)
{
    const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
    const FVec3 right = RightXZ(yaw);
    const FVec3 up = math::GetCrossProduct(forward, right);
    UInt32 index = 0;
    for (const Part &part : ProbeParts())
    {
        FVec3 offset = part.offset;
        if (index++ >= 6)
        {
            // The tongue wags side to side and flicks up and down.
            offset.x += std::sin(realTime * 11.0f) * 0.014f;
            offset.y += std::sin(realTime * 7.0f + 1.0f) * 0.008f;
        }
        const FVec3 center =
            position + (right * (offset.x * scale) + up * (offset.y * scale) + forward * (offset.z * scale));
        renderer.DrawShape(part.shape, center, part.size * scale, part.color, part.emissive, yaw, pitch);
    }
}

void GameScene::DrawPump(const FVec3 &position, const Float yaw, const Float pitch, const Float scale,
                         const Float extend)
{
    const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
    const FVec3 right = RightXZ(yaw);
    const FVec3 up = math::GetCrossProduct(forward, right);
    UInt32 index = 0;
    for (const Part &part : PumpParts())
    {
        FVec3 offset = part.offset;
        FVec3 size = part.size;
        const UInt32 here = index++;
        if (here == 4)
        {
            // The rod grows out of the barrel as the handle is pulled.
            size.z += 0.34f * extend;
            offset.z -= 0.17f * extend;
        }
        else if (here == 5)
        {
            offset.z -= 0.34f * extend;
        }
        const FVec3 center =
            position + (right * (offset.x * scale) + up * (offset.y * scale) + forward * (offset.z * scale));
        renderer.DrawShape(part.shape, center, size * scale, part.color, part.emissive, yaw, pitch);
    }
}

void GameScene::DrawMeleeTool(const FinisherId tool, const FVec3 &grip, const FVec3 &tip, const Float scale,
                              const Float glow)
{
    const FVec3 along = tip - grip;
    if (math::GetLength(along) < 0.001f)
    {
        return;
    }
    Float yaw = 0.0f;
    Float pitch = 0.0f;
    math::GetYawPitchFromDirection(along, yaw, pitch);
    switch (tool)
    {
    case FinisherId::RECTIFIER:
        DrawProbe(grip, yaw, pitch, 1.8f * scale);
        break;
    case FinisherId::PUMP:
        // Swung like a club, barrel first.
        DrawPump(grip + math::GetNormalized(along) * (0.3f * scale), yaw, pitch, 1.2f * scale, 0.0f);
        break;
    default:
    {
        // A lightsaber: a dark hilt and a hot red blade with a white core and a glow.
        const FVec3 color = FinisherColor(FinisherId::SABER);
        const FVec3 direction = math::GetNormalized(along);
        renderer.DrawShape(MeshShape::CUBE, grip - direction * (0.06f * scale), FVec3{0.07f, 0.07f, 0.18f} * scale,
                           {0.15f, 0.15f, 0.18f}, 0.0f, yaw, pitch);
        renderer.DrawBeam(grip, tip, 0.07f * scale, color, 1.0f);
        renderer.DrawBeam(grip, tip, 0.025f * scale, {1.0f, 0.9f, 0.85f}, 1.0f);
        renderer.DrawGlow((grip + tip) * 0.5f, 0.6f * scale, color, 0.4f * glow);
        break;
    }
    }
}

const Player *GameScene::FinishPartner(const Player &player) const
{
    if (previewPartner != nullptr)
    {
        return previewPartner;
    }
    const int other = player.finishVictim >= 0 ? player.finishVictim : player.finishBy;
    if (!World::Finishing(player) || other < 0 || other >= MAX_PLAYERS || !world.players[other].active)
    {
        return nullptr;
    }
    return &world.players[other];
}

Float GameScene::FinishYaw(const Player &player, const Float fallback) const
{
    const Player *partner = FinishPartner(player);
    if (partner == nullptr)
    {
        return fallback;
    }
    const FVec3 to = partner->renderPosition - player.renderPosition;
    if (LengthXZ(to) < 0.05f)
    {
        return fallback;
    }
    Float yaw = std::atan2(to.x, to.z);
    if (player.finishBy >= 0 && FinisherFromIndex(player.finishKind) == FinisherId::RECTIFIER)
    {
        // Bent over with their back to it.
        yaw += math::PI;
    }
    return yaw;
}

FVec3 GameScene::ViewmodelMuzzle() const
{
    const Player *player = LocalPlayer();
    const WeaponId weapon = player != nullptr ? player->weapon : WeaponId::RIFLE;
    const FVec3 forward = math::GetDirectionFromYawPitch(cameraYaw, cameraPitch);
    const FVec3 right = RightXZ(cameraYaw);
    const FVec3 up = math::GetCrossProduct(forward, right);
    const FVec3 base = cameraEye + (right * 0.16f + up * -0.15f + forward * 0.34f);
    return base + forward * (MuzzleDistance(weapon) * 0.75f);
}

void GameScene::DrawViewmodel()
{
    const Player *player = LocalPlayer();
    if (player == nullptr || !player->alive || thirdPerson > 0.05f || player->chickenTimer > 0.0f ||
        player->power == PowerKind::MAW || JumpscareProgress() >= 0.0f)
    {
        return;
    }
    const FVec3 forward = math::GetDirectionFromYawPitch(cameraYaw, cameraPitch);
    const FVec3 right = RightXZ(cameraYaw);
    const FVec3 up = math::GetCrossProduct(forward, right);
    const Float speed = LengthXZ(player->move.velocity);
    const Float sway = std::sin(bobPhase) * 0.012f * math::Clamp(speed / 9.5f, 0.0f, 1.0f);
    const Float lift =
        std::fabs(std::cos(bobPhase)) * 0.01f * math::Clamp(speed / 9.5f, 0.0f, 1.0f);
    const FVec3 position =
        cameraEye + (right * (0.16f + sway) + up * (-0.15f + lift - recoil * 0.012f) +
                     forward * (0.34f - recoil * 0.05f));
    if (player->infected)
    {
        // A zombie's own rotten hands, groping forward (and heaving after a vomit).
        const Float heave = math::Clamp(player->fireCooldown / VOMIT_COOLDOWN, 0.0f, 1.0f);
        const FVec3 skin{0.42f, 0.58f, 0.3f};
        for (const Float side : {-1.0f, 1.0f})
        {
            const Float grope = std::sin(bobPhase + side) * 0.03f;
            const FVec3 elbow = cameraEye + right * (0.3f * side) + up * (-0.38f - 0.1f * heave) + forward * 0.25f;
            const FVec3 hand = cameraEye + right * (0.2f * side) + up * (-0.2f + grope - 0.12f * heave) +
                               forward * (0.55f - 0.15f * heave);
            renderer.DrawBeam(elbow, hand, 0.09f, skin * 0.8f, 0.0f);
            renderer.DrawShape(MeshShape::CUBE, hand, {0.1f, 0.06f, 0.12f}, skin, 0.0f, cameraYaw, cameraPitch);
            for (int finger = -1; finger <= 1; ++finger)
            {
                const FVec3 base = hand + forward * 0.06f + right * (0.035f * static_cast<Float>(finger));
                renderer.DrawBeam(base, base + forward * 0.08f - up * 0.03f, 0.018f, skin * 0.9f, 0.0f);
            }
        }
        return;
    }
    // During a swing the gun dips out of the way and the blade slashes across the view.
    const Float swing = player->meleeTime / MELEE_SWING;
    Float dip = 0.0f;
    if (swing < 1.0f)
    {
        dip = std::sin(std::min(1.0f, swing * 1.3f) * math::PI);
        const Float t = swing;
        Float a = 0.0f;
        if (t < 0.2f)
        {
            a = -0.3f * (t / 0.2f);
        }
        else if (t < 0.45f)
        {
            const Float k = (t - 0.2f) / 0.25f;
            a = -0.3f + 1.6f * k * k * (3.0f - 2.0f * k);
        }
        else
        {
            a = 1.3f + 0.4f * (t - 0.45f) / 0.55f;
        }
        // The hand sweeps from upper left to lower right; the blade points along the sweep.
        const Float fade = t < 0.75f ? 1.0f : 1.0f - (t - 0.75f) / 0.25f;
        const FVec3 hand = cameraEye + forward * 0.42f + right * (-0.28f + 0.42f * a) + up * (0.12f - 0.2f * a) +
                           up * (-0.35f * (1.0f - fade));
        const FVec3 blade_direction =
            math::GetNormalized(forward * 0.7f + right * (0.6f - 0.4f * a) + up * (0.5f - 0.3f * a));
        const FVec3 tip = hand + blade_direction * 0.42f;
        DrawMeleeTool(FinisherFromIndex(player->finisher), hand, tip, 0.5f, fade);
    }
    const FVec3 dipped = position + up * (-0.25f * dip) + right * (0.08f * dip);
    Float reload = swing < 1.0f ? -1.0f : ReloadProgress(*player);
    // Developer aid for screenshots: EVO_RELOAD=p freezes the reload at progress p, showing each
    // gun in turn for two seconds.
    static const Char *reload_preview = std::getenv("EVO_RELOAD");
    if (reload_preview != nullptr)
    {
        Player model = *player;
        model.weapon = static_cast<WeaponId>(static_cast<int>(realTime / 2.0f) % WEAPON_COUNT);
        DrawReload(model, dipped, math::Clamp(static_cast<Float>(std::atof(reload_preview)), 0.0f, 1.0f));
        return;
    }
    if (reload < 0.0f)
    {
        DrawWeaponModel(player->weapon, dipped, cameraYaw, cameraPitch + recoil * 0.06f - dip * 0.6f, 0.75f);
        return;
    }
    DrawReload(*player, dipped, reload);
}

void GameScene::DrawReload(const Player &player, const FVec3 &position, const Float progress)
{
    constexpr Float SCALE = 0.75f;
    const ReloadLook look = ReloadLookFor(player.weapon);
    const FVec3 view_forward = math::GetDirectionFromYawPitch(cameraYaw, cameraPitch);
    const FVec3 view_right = RightXZ(cameraYaw);
    const FVec3 view_up = math::GetCrossProduct(view_forward, view_right);

    // The gun comes down and tips over at the start, and back up at the end; the work happens in
    // between (`work` runs 0 to 1). Ammo seating gives the gun a little knock.
    const Float hold = SmoothStep(progress / 0.15f) * SmoothStep((1.0f - progress) / 0.15f);
    const Float work = math::Clamp((progress - 0.15f) / 0.7f, 0.0f, 1.0f);
    const Float seat = look.style == ReloadStyle::FEED ? 0.8f : 0.85f;
    Float knock = 0.0f;
    if (look.style == ReloadStyle::ROUNDS)
    {
        const Float k = std::fmod(work * static_cast<Float>(look.rounds), 1.0f);
        knock = k > 0.6f && k < 0.8f ? std::sin((k - 0.6f) / 0.2f * math::PI) * 0.012f : 0.0f;
    }
    else if (work > seat - 0.05f && work < seat + 0.1f)
    {
        knock = std::sin((work - seat + 0.05f) / 0.15f * math::PI) * 0.02f;
    }
    // Held further out and lower so the tipped-up gun doesn't point at the camera.
    const FVec3 gun = position + view_up * (-0.1f * hold + knock) + view_right * (-0.03f * hold) +
                      view_forward * (0.1f * hold);
    const Float yaw = cameraYaw + look.yaw * 0.6f * hold;
    const Float pitch = cameraPitch + recoil * 0.06f + look.pitch * 0.45f * hold;
    const UInt32 hidden = work < seat ? look.hidden : 0;
    DrawWeaponModel(player.weapon, gun, yaw, pitch, SCALE, hidden);

    // Gun space to the world.
    const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
    const FVec3 right = RightXZ(yaw);
    const FVec3 up = math::GetCrossProduct(forward, right);
    const auto at = [&](const FVec3 &local)
    { return gun + (right * local.x + up * local.y + forward * local.z) * SCALE; };
    const FVec3 slot = at(look.slot);
    const FVec3 near = at(look.slot + look.from * 0.08f);
    const FVec3 out = at(look.slot + look.from * 0.4f);
    // Where the off hand waits, below the view.
    const FVec3 rest = cameraEye + view_forward * 0.4f + view_right * -0.02f + view_up * -0.45f;
    const auto lerp = [](const FVec3 &a, const FVec3 &b, const Float t) { return math::GetLerp(a, b, math::Clamp(t, 0.0f, 1.0f)); };

    Bool show_item = false;
    FVec3 item;
    FVec3 hand = rest;
    Bool show_old = false;
    FVec3 old;
    Float glow = 0.0f;
    switch (look.style)
    {
    case ReloadStyle::MAGAZINE:
    case ReloadStyle::CELL:
    {
        const Bool cell = look.style == ReloadStyle::CELL;
        if (work < 0.35f)
        {
            // Out with the old: a magazine drops away by itself, the hand pulls a cell.
            const Float k = work / 0.35f;
            show_old = true;
            old = cell ? lerp(slot, out, SmoothStep(k)) : lerp(slot, at(look.slot + look.from * 0.6f), k * k);
            hand = cell ? lerp(lerp(rest, slot, SmoothStep(k / 0.4f)), rest, SmoothStep((k - 0.6f) / 0.4f)) : rest;
            if (cell && k > 0.6f)
            {
                old = lerp(out, rest, SmoothStep((k - 0.6f) / 0.4f));
                hand = old;
            }
        }
        else if (work < 0.75f)
        {
            const Float k = (work - 0.35f) / 0.4f;
            show_item = true;
            item = lerp(lerp(rest, out, SmoothStep(k / 0.4f)), near, SmoothStep((k - 0.4f) / 0.6f));
            hand = item;
        }
        else if (work < seat)
        {
            show_item = true;
            item = lerp(near, slot, (work - 0.75f) / (seat - 0.75f));
            hand = item;
        }
        else
        {
            // Seated (a slap for good measure); a fresh cell glows up.
            hand = lerp(slot, rest, SmoothStep((work - seat) / 0.15f));
            glow = cell ? 1.0f - math::Clamp((work - seat) / 0.15f, 0.0f, 1.0f) : 0.0f;
        }
        break;
    }
    case ReloadStyle::ROUNDS:
    case ReloadStyle::FEED:
    {
        const int rounds = look.style == ReloadStyle::FEED ? 1 : look.rounds;
        const Float span = look.style == ReloadStyle::FEED ? seat : 1.0f;
        const Float scaled = math::Clamp(work / span, 0.0f, 0.9999f) * static_cast<Float>(rounds);
        const Float k = work >= span ? 1.0f : scaled - std::floor(scaled);
        if (k < 0.6f)
        {
            show_item = true;
            item = lerp(lerp(rest, out, SmoothStep(k / 0.25f)), near, SmoothStep((k - 0.25f) / 0.35f));
            hand = item;
        }
        else if (k < 0.8f)
        {
            show_item = true;
            item = lerp(near, slot, (k - 0.6f) / 0.2f);
            hand = item;
        }
        else
        {
            hand = lerp(slot, rest, SmoothStep((k - 0.8f) / 0.2f));
        }
        break;
    }
    }

    const FVec3 size = look.size * SCALE;
    if (show_old)
    {
        renderer.DrawShape(look.shape, old, size, look.color * 0.6f, look.emissive * 0.2f, yaw, pitch);
    }
    if (show_item)
    {
        renderer.DrawShape(look.shape, item, size, look.color, look.emissive, yaw, pitch);
    }
    if (glow > 0.0f)
    {
        renderer.DrawGlow(slot, 0.12f, look.color, 0.6f * glow);
    }
    // The off hand: a glove on a sleeve reaching up from below the view, holding the ammo.
    const FVec3 grip = hand - view_up * 0.03f - view_forward * 0.02f;
    const FVec3 elbow = cameraEye + view_forward * 0.15f + view_right * -0.14f + view_up * -0.65f;
    renderer.DrawBeam(elbow, grip, 0.032f, PlayerColor(player.colorIndex) * 0.55f, 0.0f);
    renderer.DrawShape(MeshShape::CUBE, grip, {0.045f, 0.04f, 0.05f}, {0.1f, 0.1f, 0.12f}, 0.0f, cameraYaw, cameraPitch);
}

void GameScene::DrawPlayer(const Player &player)
{
    if (player.chickenTimer > 0.0f)
    {
        DrawChicken(player);
        return;
    }
    const int index = static_cast<int>(&player - world.players.data());
    if (player.power == PowerKind::MAW && index >= 0 && index < MAX_PLAYERS && !playerMaws[index].trail.empty())
    {
        // Rises out of the floor over the first second, wearing the player's colour as a collar.
        playerMawHazard.position = FVec3{static_cast<Float>(index) * 7.0f, 0.0f, 0.0f};
        DrawMaw(playerMawHazard, playerMaws[index]);
        renderer.DrawGlow(player.renderPosition + FVec3{0.0f, 2.6f, 0.0f}, 0.6f, PlayerColor(player.colorIndex), 0.8f);
        return;
    }
    const FVec3 base = player.renderPosition;
    // Jumpscaring the local player: whichever way it was really facing, it turns its face to the camera.
    const Float scare = index == jumpscareBy ? JumpscareProgress() : -1.0f;
    Float yaw = player.renderYaw;
    if (scare >= 0.0f)
    {
        const FVec3 to_camera = cameraEye - base;
        if (LengthXZ(to_camera) > 0.01f)
        {
            yaw = std::atan2(to_camera.x, to_camera.z);
        }
    }
    yaw = FinishYaw(player, yaw);
    const FVec3 color = PlayerColor(player.colorIndex);
    const PlayerPose pose = ComputePose(player);
    const Float twist = yaw + pose.spin;
    const auto W = [&](const FVec3 &p) { return PoseToWorld(pose, base, yaw, p); };
    const Float k = pose.scale;

    // A soft contact shadow on the ground below.
    RayHit ground;
    if (world.arena.RayCast(base + FVec3{0.0f, 0.2f, 0.0f}, FVec3{0.0f, -1.0f, 0.0f}, 12.0f, ground))
    {
        const Float height = ground.distance - 0.2f;
        const Float strength = math::Clamp(1.0f - height / 6.0f, 0.0f, 1.0f);
        renderer.DrawDecal(MeshShape::DISC, base - FVec3{0.0f, height, 0.0f}, {0.0f, 1.0f, 0.0f},
                           (1.5f + height * 0.15f) * (pose.lie > 0.5f ? 1.5f : 1.0f), 0.0f, {0.0f, 0.0f, 0.0f},
                           0.6f * strength);
    }
    const SurfaceStyle armor{0.55f, renderer.SunVisibility(base + FVec3{0.0f, 1.2f, 0.0f})};
    const SurfaceStyle cloth{0.15f, armor.sun};

    // Dancing to the Dubstep Gun: the suit strobes through the rainbow, faster near the drop.
    FVec3 suit = color;
    Float suit_glow = 0.0f;
    const Bool dancing = player.danceTimer > 0.0f;
    if (dancing)
    {
        const Float hue = std::fmod(realTime * (2.0f + 4.0f * (1.0f - player.danceTimer / DANCE_SECONDS)), 1.0f);
        suit = FVec3{0.5f + 0.5f * std::cos(6.283f * hue), 0.5f + 0.5f * std::cos(6.283f * (hue - 0.333f)),
                     0.5f + 0.5f * std::cos(6.283f * (hue - 0.667f))};
        suit_glow = 0.35f + 0.65f * math::Clamp(1.0f - player.danceTimer / 0.6f, 0.0f, 1.0f);
    }
    const Bool frozen = player.freezeTimer > 0.0f;
    if (frozen)
    {
        suit = FVec3{0.6f, 0.85f, 1.0f};
        suit_glow = 0.3f;
    }
    // Infected: a rotten green suit (with a hint of who they were), sallow skin and red eyes.
    const Bool zombie = player.infected;
    if (zombie && !frozen && !dancing)
    {
        suit = FVec3{0.28f, 0.5f, 0.16f} * 0.8f + color * 0.15f;
    }

    // The body itself: the player's character (game_scene_characters.cpp).
    BodyDraw body;
    body.player = &player;
    body.pose = &pose;
    body.base = base;
    body.yaw = yaw;
    body.suit = suit;
    body.suitGlow = suit_glow;
    body.zombie = zombie;
    body.frozen = frozen;
    body.dancing = dancing;
    body.scare = scare;
    body.armor = armor;
    body.cloth = cloth;
    DrawBody(body);

    if (pose.showGun)
    {
        const FVec3 gun_position = W(pose.gun);
        DrawWeaponModel(player.weapon, gun_position, yaw, player.renderPitch + pose.gunTilt, 1.4f * k);
        if (player.fireFlash > 0.0f)
        {
            const FVec3 muzzle = gun_position + math::GetDirectionFromYawPitch(yaw, player.renderPitch) * 0.65f;
            renderer.DrawShape(MeshShape::SPHERE, muzzle, {0.25f, 0.25f, 0.25f}, GetWeaponDef(player.weapon).color, 1.0f);
            renderer.DrawGlow(muzzle, 0.9f, GetWeaponDef(player.weapon).color, 0.5f);
        }
    }

    if (dancing)
    {
        // A disco ball spins over the dancer's head, throwing beams of colored light around.
        const FVec3 ball = base + FVec3{0.0f, 2.5f * k + 0.1f * std::sin(realTime * 3.0f), 0.0f};
        renderer.DrawShape(MeshShape::SPHERE, ball, {0.42f, 0.42f, 0.42f}, {0.75f, 0.78f, 0.85f}, 0.3f, realTime * 2.0f,
                           0.0f, 0.0f, SurfaceStyle{1.0f, 1.0f});
        renderer.DrawShape(MeshShape::CUBE, ball + FVec3{0.0f, 0.45f, 0.0f}, {0.02f, 0.5f, 0.02f}, {0.6f, 0.6f, 0.6f});
        for (int i = 0; i < 6; ++i)
        {
            const Float fi = static_cast<Float>(i);
            const Float angle = realTime * 2.0f + fi * 1.047f;
            const FVec3 hue{0.5f + 0.5f * std::cos(fi), 0.5f + 0.5f * std::cos(fi + 2.1f), 0.5f + 0.5f * std::cos(fi + 4.2f)};
            const FVec3 direction = math::GetNormalized(FVec3{std::sin(angle), -0.55f - 0.25f * std::sin(fi * 2.0f), std::cos(angle)});
            renderer.DrawBeam(ball, ball + direction * 5.0f, 0.06f, hue, 1.0f);
            renderer.DrawGlow(ball + direction * 0.25f, 0.18f, hue, 0.6f);
        }
        renderer.DrawGlow(body.chestWorld, 1.6f * k, suit, 0.18f + 0.3f * suit_glow);
    }
    const FinisherId tool = FinisherFromIndex(World::Finishing(player) ? player.finishKind : player.finisher);
    if (pose.blade)
    {
        DrawMeleeTool(tool, W(pose.hand[1]), W(pose.bladeTip), k);
    }
    if (pose.pumpHandle >= 0.0f)
    {
        // The pump stands on the floor in front, handle up; a hose runs from its foot to the
        // victim's mouth (fed in during the first moments).
        DrawPump(W(FVec3{0.0f, 0.42f, 0.5f}), twist, -math::PI * 0.5f, 1.6f * k, pose.pumpHandle);
        const Player *victim = FinishPartner(player);
        if (victim != nullptr)
        {
            const Float swell = PumpSwell(player.finishTime);
            const FVec3 facing = math::GetNormalized(player.renderPosition - victim->renderPosition +
                                                     FVec3{0.0f, 0.0f, 0.001f});
            FVec3 mouth = victim->renderPosition +
                          FVec3{0.0f, 1.58f * (1.0f + 0.85f * swell) + 0.25f * swell, 0.0f} +
                          FVec3{facing.x, 0.0f, facing.z} * (0.2f * (1.0f + 0.85f * swell));
            const FVec3 hand = W(pose.hand[1]);
            if (player.finishTime < PUMP_HOSE)
            {
                mouth = math::GetLerp(hand, mouth, math::Clamp(player.finishTime / PUMP_HOSE, 0.0f, 1.0f));
            }
            const FVec3 foot = W(FVec3{0.12f, 0.08f, 0.5f});
            // A sagging hose in a few segments.
            constexpr int SEGMENTS = 8;
            FVec3 previous = foot;
            for (int n = 1; n <= SEGMENTS; ++n)
            {
                const Float u = static_cast<Float>(n) / static_cast<Float>(SEGMENTS);
                const FVec3 point = math::GetLerp(foot, mouth, u) + FVec3{0.0f, -0.35f * std::sin(u * math::PI), 0.0f};
                renderer.DrawBeam(previous, point, 0.045f * k, {0.15f, 0.15f, 0.17f}, 0.0f);
                previous = point;
            }
            // Air rushing down the hose on every push.
            if (PumpHandle(player.finishTime) < 0.6f && player.finishTime > PUMP_HOSE)
            {
                const Float u = std::fmod(realTime * 3.0f, 1.0f);
                const FVec3 puff = math::GetLerp(foot, mouth, u) + FVec3{0.0f, -0.35f * std::sin(u * math::PI), 0.0f};
                renderer.DrawGlow(puff, 0.25f, FinisherColor(FinisherId::PUMP), 0.6f);
            }
        }
    }
    if (player.finishBy >= 0 && FinisherFromIndex(player.finishKind) == FinisherId::RECTIFIER &&
        player.finishTime >= RECTIFIER_STAB)
    {
        // The probe's in: the fuse fizzes at their behind.
        const Float fizz = math::Clamp((player.finishTime - RECTIFIER_STAB) / 0.5f, 0.0f, 1.0f);
        renderer.DrawGlow(W(FVec3{0.0f, 0.85f, -0.3f}), (0.4f + 0.6f * fizz) * k, {1.0f, 0.8f, 0.3f},
                          0.4f + 0.3f * std::fabs(std::sin(realTime * 40.0f)));
    }
    if (frozen)
    {
        // Encased in ice: jagged shards over the body and a frosty halo.
        static const FVec3 SHARDS[] = {{0.3f, 0.5f, 0.2f},  {-0.3f, 0.7f, -0.1f}, {0.1f, 1.2f, 0.3f},
                                       {-0.2f, 1.5f, 0.2f}, {0.35f, 1.4f, -0.2f}, {-0.35f, 0.25f, 0.15f},
                                       {0.0f, 1.85f, 0.0f}, {0.2f, 0.9f, -0.3f}};
        for (size_t n = 0; n < sizeof(SHARDS) / sizeof(SHARDS[0]); ++n)
        {
            const Float fn = static_cast<Float>(n);
            renderer.DrawShape(MeshShape::CUBE, W(SHARDS[n]), FVec3{0.22f, 0.4f, 0.22f} * k, {0.75f, 0.92f, 1.0f},
                               0.35f, twist + fn * 0.9f, 0.4f * std::sin(fn * 2.0f), 0.5f * std::cos(fn * 1.3f),
                               SurfaceStyle{1.0f, armor.sun});
        }
        renderer.DrawGlow(W(FVec3{0.0f, 0.95f, 0.0f}), 1.5f * k, {0.6f, 0.9f, 1.0f}, 0.3f);
    }
    if (player.rocketTimer > 0.0f)
    {
        // The Rectifier stays stuck in their behind, handle out, with a jet of flame roaring out of it.
        DrawProbe(W(FVec3{0.0f, 0.72f, -0.72f}), twist, 0.35f, 1.3f * k);
        const FVec3 nozzle = W(FVec3{0.0f, 0.62f, -0.98f});
        const Float flicker = 0.85f + 0.15f * std::sin(realTime * 60.0f);
        const FVec3 down = W(FVec3{0.0f, -0.6f, -1.3f}) - nozzle;
        renderer.DrawBeam(nozzle, nozzle + down * (1.6f * flicker), 0.3f * k, {1.0f, 0.55f, 0.15f}, 1.0f);
        renderer.DrawBeam(nozzle, nozzle + down * (0.9f * flicker), 0.14f * k, {1.0f, 0.95f, 0.7f}, 1.0f);
        renderer.DrawGlow(nozzle, 1.6f * k, {1.0f, 0.6f, 0.2f}, 0.7f);
        renderer.DrawGlow(W(FVec3{0.0f, 0.85f, -0.35f}), 0.6f * k, FinisherColor(FinisherId::RECTIFIER), 0.5f);
    }
    if (player.floatTimer > 0.0f)
    {
        // Caught in the grav field: a lavender bubble with rings spinning round it.
        const FVec3 color = GetWeaponDef(WeaponId::GRAV).color;
        const FVec3 middle = W(FVec3{0.0f, 0.95f, 0.0f});
        renderer.DrawGlow(middle, 1.6f * k, color, 0.3f);
        for (int n = 0; n < 2; ++n)
        {
            renderer.DrawShape(MeshShape::SPHERE, middle, FVec3{2.0f, 0.04f, 2.0f} * k, color, 1.0f,
                               realTime * (n == 0 ? 3.0f : -2.0f), n == 0 ? 0.5f : -0.4f, 0.0f);
        }
    }
    DrawPowerEffects(player);
    if (player.emote == Emote::PLAY_DEAD && pose.lie > 0.8f)
    {
        // Little stars circle the head.
        for (int i = 0; i < 3; ++i)
        {
            const Float angle = realTime * 4.0f + static_cast<Float>(i) * 2.094f;
            const FVec3 star = body.headWorld + FVec3{std::sin(angle) * 0.35f, 0.3f, std::cos(angle) * 0.35f};
            renderer.DrawShape(MeshShape::SPHERE, star, {0.09f, 0.09f, 0.09f}, {1.0f, 0.9f, 0.3f}, 1.0f);
            renderer.DrawGlow(star, 0.2f, {1.0f, 0.9f, 0.3f}, 0.4f);
        }
    }
}

void GameScene::DrawPickups()
{
    for (const Pickup &pickup : world.pickups)
    {
        const FVec3 color = PickupColor(pickup.kind);
        renderer.DrawShape(
            MeshShape::CUBE, pickup.position + FVec3{0.0f, 0.03f, 0.0f}, {1.0f, 0.06f, 1.0f},
            {0.12f, 0.12f, 0.15f}
        );
        renderer.DrawShape(
            MeshShape::CUBE, pickup.position + FVec3{0.0f, 0.04f, 0.0f}, {0.75f, 0.065f, 0.75f},
            pickup.available ? color : color * 0.2f, 1.0f
        );
        if (!pickup.available)
        {
            continue;
        }
        const Float phase = realTime * 2.0f + pickup.position.x * 0.3f + pickup.position.z * 0.17f;
        const FVec3 center = pickup.position + FVec3{0.0f, 0.75f + std::sin(phase) * 0.12f, 0.0f};
        const Float spin = realTime * 1.6f;
        renderer.DrawGlow(center, pickup.kind == PickupKind::MEGA_HEALTH ? 2.2f : 1.4f, color,
                          0.16f + 0.05f * std::sin(phase * 1.5f));
        switch (pickup.kind)
        {
        case PickupKind::HEALTH:
            renderer.DrawShape(MeshShape::CUBE, center, {0.42f, 0.42f, 0.42f}, {0.92f, 0.92f, 0.94f}, 0.2f, spin);
            renderer.DrawShape(MeshShape::CUBE, center, {0.3f, 0.1f, 0.46f}, color, 1.0f, spin);
            renderer.DrawShape(MeshShape::CUBE, center, {0.1f, 0.3f, 0.46f}, color, 1.0f, spin);
            renderer.DrawShape(MeshShape::CUBE, center, {0.46f, 0.1f, 0.3f}, color, 1.0f, spin);
            renderer.DrawShape(MeshShape::CUBE, center, {0.46f, 0.3f, 0.1f}, color, 1.0f, spin);
            break;
        case PickupKind::MEGA_HEALTH:
        {
            const Float pulse = 0.75f + 0.08f * std::sin(realTime * 5.0f);
            renderer.DrawShape(MeshShape::SPHERE, center, {pulse, pulse, pulse}, color, 1.0f);
            renderer.DrawShape(MeshShape::CUBE, center, {0.95f, 0.08f, 0.08f}, {1, 1, 1}, 1.0f, spin);
            renderer.DrawShape(MeshShape::CUBE, center, {0.08f, 0.95f, 0.08f}, {1, 1, 1}, 1.0f, spin);
            break;
        }
        case PickupKind::ARMOR:
            renderer.DrawShape(
                MeshShape::CUBE, center, {0.62f, 0.5f, 0.22f}, color * 0.8f, 0.3f, spin
            );
            renderer.DrawShape(
                MeshShape::CUBE, center + FVec3{0.0f, 0.3f, 0.0f}, {0.42f, 0.1f, 0.2f}, color, 1.0f,
                spin
            );
            break;
        case PickupKind::WEAPON_NOVA:
            DrawWeaponModel(WeaponId::NOVA, center, spin, 0.0f, 2.2f);
            break;
        case PickupKind::WEAPON_RAIL:
            DrawWeaponModel(WeaponId::RAIL, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_SCATTER:
            DrawWeaponModel(WeaponId::SCATTER, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_DUBSTEP:
            DrawWeaponModel(WeaponId::DUBSTEP, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_PEEL:
            DrawWeaponModel(WeaponId::PEEL, center, spin, 0.0f, 2.2f);
            break;
        case PickupKind::WEAPON_CRICKET:
            // It's small even as a pickup.
            DrawWeaponModel(WeaponId::CRICKET, center, spin, 0.0f, 2.4f);
            break;
        case PickupKind::WEAPON_GRAV:
            DrawWeaponModel(WeaponId::GRAV, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_SHRINK:
            DrawWeaponModel(WeaponId::SHRINK, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_SWAP:
            DrawWeaponModel(WeaponId::SWAP, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_SINGULARITY:
            DrawWeaponModel(WeaponId::SINGULARITY, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_FREEZE:
            DrawWeaponModel(WeaponId::FREEZE, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::WEAPON_CLUCKER:
            DrawWeaponModel(WeaponId::CLUCKER, center, spin, 0.0f, 2.0f);
            break;
        case PickupKind::GRENADES:
            for (int i = 0; i < 2; ++i)
            {
                const FVec3 offset = ForwardXZ(spin + static_cast<Float>(i) * math::PI) * 0.17f;
                DrawGrenade(center + offset, spin, color, 0.0f);
            }
            break;
        case PickupKind::MINES:
            for (int i = 0; i < 2; ++i)
            {
                DrawMine(center + FVec3{0.0f, static_cast<Float>(i) * 0.16f - 0.08f, 0.0f}, spin, color,
                         0.5f + 0.5f * std::sin(realTime * 6.0f + static_cast<Float>(i)));
            }
            break;
        default:
            for (int i = 0; i < 3; ++i)
            {
                const FVec3 offset = ForwardXZ(spin + static_cast<Float>(i) * 2.094f) * 0.18f;
                renderer.DrawShape(
                    MeshShape::CUBE, center + offset, {0.16f, 0.24f, 0.16f}, color, 0.7f, spin
                );
            }
            break;
        }
    }
}

void GameScene::DrawMaw(const Hazard &hazard, const HazardState &state)
{
    // Coming or going: the whole serpent sinks into (or rises out of) the floor.
    const Float presence = World::MawPresence(state);
    const FVec3 sink{0.0f, -(1.0f - presence) * 3.6f, 0.0f};
    const Float yaw = state.renderYaw;
    const FVec3 forward{std::sin(yaw), 0.0f, std::cos(yaw)};
    if (state.rageTimer > 0.0f)
    {
        // Enraged: a pulsing red haze round the head.
        const Float pulse = 0.5f + 0.5f * std::sin(realTime * 14.0f);
        const FVec3 head = state.renderPosition + sink + FVec3{0.0f, 1.3f, 0.0f};
        renderer.DrawGlow(head, 2.6f + 0.6f * pulse, {1.0f, 0.1f, 0.05f}, 0.25f + 0.2f * pulse);
        renderer.AddLight(DynamicLight{head, FVec3{1.0f, 0.15f, 0.05f} * (2.0f + 2.0f * pulse), 8.0f});
    }
    const FVec3 right = RightXZ(yaw);
    const Float clock = world.hazardClock;
    const Float seed = hazard.position.x * 0.13f;

    // How far the jaws are open: breathing when idle, wider while hunting, gaping while winding
    // up, snapped shut and chewing afterwards.
    Float open = 0.12f + 0.05f * std::sin(clock * 1.7f + seed);
    Float rear = 0.0f;
    Bool angry = state.hunting >= 0;
    if (state.hunting >= 0)
    {
        open += 0.15f + 0.05f * std::sin(clock * 9.0f);
    }
    if (state.maw == MawState::WINDUP)
    {
        const Float t = math::Clamp(state.timer / MAW_WINDUP, 0.0f, 1.0f);
        open = 0.3f + 0.75f * t * t * (3.0f - 2.0f * t) + 0.03f * std::sin(clock * 50.0f);
        rear = t;
        angry = true;
    }
    else if (state.maw == MawState::COOLDOWN)
    {
        const Float t = state.timer;
        open = t < 0.1f ? 0.0f : 0.12f * std::fabs(std::sin(t * 8.0f)) * math::Clamp(1.4f - t, 0.0f, 1.0f);
        rear = math::Clamp(1.0f - t * 4.0f, 0.0f, 1.0f);
        angry = t < 0.8f;
    }

    const FVec3 flesh{0.34f, 0.1f, 0.15f};
    const FVec3 belly{0.62f, 0.42f, 0.3f};
    const SurfaceStyle wet{0.85f, 1.0f};

    // Body: segments spaced along the trail behind the head, swaying side to side and
    // tapering to the tail. Every other segment carries a ridge of spines.
    size_t cursor = 0;
    Float walked = 0.0f;
    Float wanted = 1.0f;
    for (int i = 0; i < MAW_SEGMENTS && cursor + 1 < state.trail.size(); ++i)
    {
        while (cursor + 1 < state.trail.size())
        {
            const Float step = math::GetLength(state.trail[cursor + 1] - state.trail[cursor]);
            if (walked + step >= wanted)
            {
                break;
            }
            walked += step;
            ++cursor;
        }
        if (cursor + 1 >= state.trail.size())
        {
            break;
        }
        const FVec3 a = state.trail[cursor];
        const FVec3 b = state.trail[cursor + 1];
        const Float step = std::max(0.001f, math::GetLength(b - a));
        const FVec3 p = math::GetLerp(a, b, math::Clamp((wanted - walked) / step, 0.0f, 1.0f));
        const Float t = static_cast<Float>(i) / static_cast<Float>(MAW_SEGMENTS - 1);
        const Float radius = 0.95f - 0.65f * t;
        const Float segment_yaw = std::atan2(a.x - b.x, a.z - b.z);
        const FVec3 side = RightXZ(segment_yaw);
        const Float sway = std::sin(clock * 6.0f - static_cast<Float>(i) * 0.7f) * 0.18f * (0.3f + t);
        const FVec3 center = p + sink + side * sway + FVec3{0.0f, radius * 0.85f + 0.04f * std::sin(clock * 4.0f - static_cast<Float>(i)), 0.0f};
        const FVec3 skin = i % 3 == 1 ? flesh * 0.65f : flesh;
        renderer.DrawShape(MeshShape::SPHERE, center, FVec3{radius * 2.1f, radius * 1.7f, radius * 2.4f}, skin, 0.0f,
                           segment_yaw, 0.0f, 0.0f, wet);
        renderer.DrawShape(MeshShape::SPHERE, center - FVec3{0.0f, radius * 0.35f, 0.0f},
                           FVec3{radius * 1.6f, radius * 1.1f, radius * 2.0f}, belly, 0.0f, segment_yaw, 0.0f, 0.0f, wet);
        if (i % 2 == 0)
        {
            renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, radius * 0.95f, 0.0f},
                               FVec3{0.08f, 0.45f, 0.3f} * (radius + 0.3f), {0.85f, 0.78f, 0.62f}, 0.0f, segment_yaw);
        }
        wanted += MAW_SEGMENT_SPACING;
    }

    // Head: rears up while winding up to strike.
    const FVec3 base = state.renderPosition + sink + FVec3{0.0f, 0.15f + rear * 0.6f, 0.0f};
    constexpr Float S = 1.0f;
    const auto at = [&](const Float ahead, const Float up, const Float side)
    { return base + (forward * ahead + FVec3{0.0f, up, 0.0f} + right * side) * S; };
    renderer.DrawShape(MeshShape::SPHERE, at(-0.35f, 0.75f, 0.0f), FVec3{2.3f, 1.6f, 2.3f} * S, flesh, 0.0f, yaw, 0.0f,
                       0.0f, wet);
    for (int i = 0; i < 4; ++i)
    {
        const Float side = i < 2 ? -1.0f : 1.0f;
        const Float k = static_cast<Float>(i % 2);
        renderer.DrawShape(MeshShape::SPHERE, at(-0.6f - 0.3f * k, 1.1f + 0.3f * k, side * (0.75f + 0.15f * k)),
                           FVec3{0.45f, 0.4f, 0.45f} * S, flesh * 1.3f, 0.0f, 0.0f, 0.0f, 0.0f, wet);
    }
    const FVec3 hinge = at(0.45f, 0.75f, 0.0f);
    const auto along = [&](const Float direction, const Float pitch, const Float length)
    { return math::GetDirectionFromYawPitch(direction, pitch) * (length * S); };
    const Float upper = open;
    const Float lower = -open * 0.45f;
    renderer.DrawShape(MeshShape::SPHERE, hinge + forward * (0.4f * S), FVec3{1.3f, 0.2f + open * 0.9f, 1.3f} * S,
                       angry ? FVec3{0.9f, 0.08f, 0.05f} : FVec3{0.55f, 0.06f, 0.1f}, 0.9f, yaw);
    renderer.DrawShape(MeshShape::SPHERE, hinge + along(yaw, upper, 0.85f) + FVec3{0.0f, 0.18f * S, 0.0f},
                       FVec3{2.1f, 0.6f, 1.9f} * S, flesh * 1.15f, 0.0f, yaw, upper, 0.0f, wet);
    renderer.DrawShape(MeshShape::SPHERE, hinge + along(yaw, lower, 0.85f) - FVec3{0.0f, 0.3f * S, 0.0f},
                       FVec3{1.9f, 0.5f, 1.8f} * S, flesh * 1.05f, 0.0f, yaw, lower, 0.0f, wet);
    const FVec3 tooth{0.95f, 0.9f, 0.78f};
    for (int k = -3; k <= 3; ++k)
    {
        const Float spread = static_cast<Float>(k) * 0.24f;
        const Float reach = 1.55f - std::fabs(static_cast<Float>(k)) * 0.07f;
        const Float length = 0.55f - std::fabs(static_cast<Float>(k)) * 0.06f;
        const FVec3 top = hinge + along(yaw + spread, upper, reach) - FVec3{0.0f, 0.08f * S, 0.0f};
        renderer.DrawShape(MeshShape::CUBE, top, FVec3{0.13f, length, 0.13f} * S, tooth, 0.0f, yaw + spread + 0.785f,
                           upper, 0.0f, SurfaceStyle{0.6f, 1.0f});
        if (k > -3 && k < 3)
        {
            const FVec3 bottom = hinge + along(yaw + spread * 1.1f, lower, reach - 0.1f) - FVec3{0.0f, 0.15f * S, 0.0f};
            renderer.DrawShape(MeshShape::CUBE, bottom, FVec3{0.11f, length * 0.75f, 0.11f} * S, tooth, 0.0f,
                               yaw + spread + 0.785f, lower, 0.0f, SurfaceStyle{0.6f, 1.0f});
        }
    }
    const FVec3 eye_color = angry ? FVec3{1.0f, 0.12f, 0.05f} : FVec3{1.0f, 0.82f, 0.2f};
    for (int side = -1; side <= 1; side += 2)
    {
        const Float sway = 0.08f * std::sin(clock * 2.3f + static_cast<Float>(side));
        const FVec3 stalk = at(-0.1f, 1.5f, static_cast<Float>(side) * 0.5f);
        const FVec3 eye = at(0.05f, 1.95f, static_cast<Float>(side) * 0.5f + sway);
        renderer.DrawShape(MeshShape::CUBE, stalk + FVec3{0.0f, 0.2f * S, 0.0f}, FVec3{0.12f, 0.5f, 0.12f} * S, flesh,
                           0.0f, yaw);
        renderer.DrawShape(MeshShape::SPHERE, eye, FVec3{0.32f, 0.32f, 0.32f} * S, {0.95f, 0.92f, 0.85f}, 0.2f);
        renderer.DrawShape(MeshShape::SPHERE, eye + forward * (0.12f * S), FVec3{0.15f, 0.19f, 0.15f} * S, eye_color, 1.0f,
                           yaw);
        renderer.DrawGlow(eye, 0.7f * S, eye_color, angry ? 0.5f : 0.25f);
    }
}

void GameScene::DrawHazards()
{
    const Float clock = world.hazardClock;
    for (size_t h = 0; h < world.arena.hazards.size(); ++h)
    {
        const Hazard &hazard = world.arena.hazards[h];
        const primitive::AxisAlignedBox &area = hazard.area;
        const FVec3 size{area.max.x - area.min.x, 0.0f, area.max.z - area.min.z};
        switch (hazard.kind)
        {
        case HazardKind::LAVA:
        {
            const Float surface = -0.5f;
            const Float wave = 0.5f + 0.5f * std::sin(clock * 1.3f + hazard.position.x);
            renderer.DrawShape(MeshShape::CUBE, {hazard.position.x, surface, hazard.position.z},
                               {size.x, 0.05f, size.z}, math::GetLerp(FVec3{0.75f, 0.16f, 0.02f}, FVec3{0.9f, 0.28f, 0.03f}, wave),
                               0.9f);
            // Hot streaks drifting across the surface.
            for (int i = 0; i < 4; ++i)
            {
                const Float fi = static_cast<Float>(i);
                const Float u = std::fmod(clock * 0.05f * (1.0f + fi * 0.3f) + fi * 0.27f, 1.0f);
                const FVec3 streak{area.min.x + size.x * (0.1f + 0.8f * u), surface + 0.03f,
                                   area.min.z + size.z * (0.15f + 0.7f * (0.5f + 0.45f * std::sin(clock * 0.2f + fi * 2.0f)))};
                renderer.DrawShape(MeshShape::SPHERE, streak, {std::min(size.x, size.z) * 0.45f, 0.03f, 0.25f},
                                   {1.0f, 0.62f, 0.15f}, 1.0f, fi * 0.9f + clock * 0.03f);
            }
            // Slow-drifting crust and a few bubbles that swell and pop.
            for (int i = 0; i < 5; ++i)
            {
                const Float fi = static_cast<Float>(i);
                const Float u = 0.5f + 0.4f * std::sin(clock * 0.11f + fi * 2.1f);
                const Float v = 0.5f + 0.4f * std::cos(clock * 0.09f + fi * 1.7f);
                const FVec3 crust{area.min.x + size.x * u, surface + 0.03f, area.min.z + size.z * v};
                renderer.DrawShape(MeshShape::SPHERE, crust, {0.9f, 0.05f, 0.7f}, {0.16f, 0.05f, 0.03f}, 0.0f,
                                   clock * 0.05f + fi);
            }
            for (int i = 0; i < 3; ++i)
            {
                const Float cycle = clock * 0.6f + static_cast<Float>(i) * 0.37f + hazard.position.z * 0.1f;
                const Float t = cycle - std::floor(cycle);
                const UInt32 seed = math::GetHash(static_cast<UInt32>(std::floor(cycle)) * 31U + static_cast<UInt32>(i) + static_cast<UInt32>(h) * 977U);
                const Float u = 0.15f + 0.7f * static_cast<Float>(seed & 0xFF) / 255.0f;
                const Float v = 0.15f + 0.7f * static_cast<Float>((seed >> 8) & 0xFF) / 255.0f;
                const Float r = 0.1f + 0.35f * t;
                renderer.DrawShape(MeshShape::SPHERE, {area.min.x + size.x * u, surface + r * 0.3f, area.min.z + size.z * v},
                                   {r, r * 0.8f, r}, {1.0f, 0.7f, 0.2f}, 1.0f);
            }
            renderer.DrawGlow({hazard.position.x, 0.2f, hazard.position.z}, std::max(size.x, size.z) * 0.75f,
                              {1.0f, 0.4f, 0.08f}, 0.18f + 0.06f * wave);
            break;
        }
        case HazardKind::SPIKES:
        {
            const Float extension = SpikeExtension(hazard, clock);
            const Float t = std::fmod(clock + hazard.phase, SPIKE_PERIOD);
            const Bool warning = t > SPIKE_WARN - 0.2f && t < SPIKE_FIRE;
            renderer.DrawShape(MeshShape::CUBE, hazard.position + FVec3{0.0f, 0.02f, 0.0f}, {size.x + 0.2f, 0.04f, size.z + 0.2f},
                               {0.22f, 0.2f, 0.2f}, 0.0f, 0.0f, 0.0f, 0.0f, SurfaceStyle{0.5f, 1.0f});
            renderer.DrawShape(MeshShape::CUBE, hazard.position + FVec3{0.0f, 0.025f, 0.0f}, {size.x, 0.045f, size.z},
                               warning ? FVec3{0.9f, 0.12f, 0.05f} * (0.6f + 0.4f * std::sin(t * 30.0f)) : FVec3{0.3f, 0.3f, 0.33f},
                               warning ? 0.8f : 0.0f, 0.0f, 0.0f, 0.0f, SurfaceStyle{0.7f, 1.0f});
            if (warning)
            {
                renderer.DrawGlow(hazard.position + FVec3{0.0f, 0.3f, 0.0f}, std::max(size.x, size.z) * 0.7f,
                                  {1.0f, 0.15f, 0.05f}, 0.2f);
            }
            constexpr Float SPACING = 0.75f;
            const int nx = std::max(1, static_cast<int>(size.x / SPACING));
            const int nz = std::max(1, static_cast<int>(size.z / SPACING));
            for (int ix = 0; ix < nx; ++ix)
            {
                for (int iz = 0; iz < nz; ++iz)
                {
                    const FVec3 spot{area.min.x + (static_cast<Float>(ix) + 0.5f) * size.x / static_cast<Float>(nx), 0.0f,
                                     area.min.z + (static_cast<Float>(iz) + 0.5f) * size.z / static_cast<Float>(nz)};
                    if (extension <= 0.01f)
                    {
                        renderer.DrawShape(MeshShape::CUBE, spot + FVec3{0.0f, 0.05f, 0.0f}, {0.16f, 0.01f, 0.16f},
                                           {0.04f, 0.04f, 0.05f});
                        continue;
                    }
                    const Float height = 1.1f * extension;
                    renderer.DrawShape(MeshShape::CUBE, spot + FVec3{0.0f, height * 0.5f, 0.0f}, {0.1f, height, 0.1f},
                                       {0.62f, 0.62f, 0.66f}, 0.0f, 0.785f, 0.0f, 0.0f, SurfaceStyle{0.9f, 1.0f});
                    renderer.DrawShape(MeshShape::CUBE, spot + FVec3{0.0f, height + 0.06f, 0.0f}, {0.05f, 0.12f, 0.05f},
                                       {0.8f, 0.8f, 0.85f}, 0.0f, 0.785f, 0.0f, 0.0f, SurfaceStyle{0.9f, 1.0f});
                }
            }
            break;
        }
        case HazardKind::MAW:
            if (h < world.hazardStates.size() && !world.hazardStates[h].away)
            {
                const HazardState &state = world.hazardStates[h];
                if (state.phase != MonsterPhase::ACTIVE && state.gate)
                {
                    const Float presence = World::MawPresence(state);
                    DrawGate(state.renderPosition, std::min(1.0f, std::sin(presence * math::PI) * 2.0f + 0.15f),
                             {0.85f, 0.2f, 0.45f});
                }
                DrawMaw(hazard, state);
            }
            break;
        }
    }
}

void GameScene::DrawJumpPads()
{
    for (const JumpPad &pad : world.arena.jumpPads)
    {
        const FVec3 center{(pad.trigger.min.x + pad.trigger.max.x) * 0.5f, pad.trigger.min.y + 0.15f,
                           (pad.trigger.min.z + pad.trigger.max.z) * 0.5f};
        const Float glow = 0.6f + 0.4f * std::sin(realTime * 4.0f);
        renderer.DrawShape(
            MeshShape::CUBE, center + FVec3{0.0f, 0.02f, 0.0f}, {1.4f, 0.03f, 1.4f},
            FVec3{0.3f, 1.0f, 1.0f} * glow, 1.0f
        );
        for (int i = 0; i < 3; ++i)
        {
            const Float t = std::fmod(realTime * 0.8f + static_cast<Float>(i) / 3.0f, 1.0f);
            const Float size = 1.6f * (1.0f - t * 0.6f);
            const FVec3 color = FVec3{0.3f, 0.95f, 1.0f} * (1.0f - t);
            const FVec3 ring = center + FVec3{0.0f, t * 2.6f, 0.0f};
            renderer.DrawShape(
                MeshShape::CUBE, ring + FVec3{size * 0.5f, 0.0f, 0.0f}, {0.05f, 0.05f, size}, color,
                1.0f
            );
            renderer.DrawShape(
                MeshShape::CUBE, ring + FVec3{-size * 0.5f, 0.0f, 0.0f}, {0.05f, 0.05f, size},
                color, 1.0f
            );
            renderer.DrawShape(
                MeshShape::CUBE, ring + FVec3{0.0f, 0.0f, size * 0.5f}, {size, 0.05f, 0.05f}, color,
                1.0f
            );
            renderer.DrawShape(
                MeshShape::CUBE, ring + FVec3{0.0f, 0.0f, -size * 0.5f}, {size, 0.05f, 0.05f},
                color, 1.0f
            );
        }
    }
}

void GameScene::DrawGrenade(const FVec3 &center, const Float spin, const FVec3 &light, const Float blink)
{
    const FVec3 body{0.24f, 0.27f, 0.2f};
    renderer.DrawShape(MeshShape::SPHERE, center, {0.24f, 0.28f, 0.24f}, body, 0.0f, spin, 0.0f, 0.0f,
                       SurfaceStyle{0.6f, 1.0f});
    renderer.DrawShape(MeshShape::CUBE, center, {0.255f, 0.04f, 0.255f}, light * 0.6f, 0.6f, spin);
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, 0.15f, 0.0f}, {0.08f, 0.06f, 0.08f}, DARK, 0.0f, spin);
    if (blink > 0.0f)
    {
        renderer.DrawShape(MeshShape::SPHERE, center + FVec3{0.0f, 0.19f, 0.0f}, {0.06f, 0.06f, 0.06f}, light, 1.0f);
        renderer.DrawGlow(center + FVec3{0.0f, 0.19f, 0.0f}, 0.55f, light, 0.3f * blink);
    }
}

void GameScene::DrawMine(const FVec3 &center, const Float spin, const FVec3 &light, const Float blink)
{
    renderer.DrawShape(MeshShape::SPHERE, center, {0.5f, 0.14f, 0.5f}, {0.16f, 0.16f, 0.18f}, 0.0f, spin, 0.0f,
                       0.0f, SurfaceStyle{0.7f, 1.0f});
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, 0.04f, 0.0f}, {0.42f, 0.05f, 0.08f},
                       {0.3f, 0.3f, 0.32f}, 0.0f, spin);
    renderer.DrawShape(MeshShape::CUBE, center + FVec3{0.0f, 0.04f, 0.0f}, {0.08f, 0.05f, 0.42f},
                       {0.3f, 0.3f, 0.32f}, 0.0f, spin);
    renderer.DrawShape(MeshShape::SPHERE, center + FVec3{0.0f, 0.07f, 0.0f}, {0.1f, 0.06f, 0.1f},
                       light * (0.25f + 0.75f * blink), 1.0f);
    if (blink > 0.0f)
    {
        renderer.DrawGlow(center + FVec3{0.0f, 0.1f, 0.0f}, 0.8f, light, 0.4f * blink);
    }
}

void GameScene::DrawProjectiles()
{
    for (const Projectile &projectile : world.projectiles)
    {
        const FVec3 &p = projectile.position;
        const Float seed = static_cast<Float>(projectile.id);
        switch (projectile.kind)
        {
        case ProjectileKind::CRICKET:
        {
            // A tiny hot pellet; the blast is the surprise.
            const FVec3 color = GetWeaponDef(WeaponId::CRICKET).color;
            renderer.DrawShape(MeshShape::SPHERE, p, {0.12f, 0.12f, 0.12f}, {1.0f, 1.0f, 1.0f}, 1.0f);
            renderer.DrawGlow(p, 0.8f, color, 0.6f);
            break;
        }
        case ProjectileKind::GRAV:
        {
            // A wobbling lavender orb with three motes circling it.
            const FVec3 color = GetWeaponDef(WeaponId::GRAV).color;
            const Float pulse = 0.42f + 0.06f * std::sin(realTime * 12.0f + seed);
            renderer.DrawShape(MeshShape::SPHERE, p, {pulse, pulse, pulse}, color, 1.0f);
            for (int k = 0; k < 3; ++k)
            {
                const Float angle = realTime * 7.0f + static_cast<Float>(k) * 2.094f;
                const FVec3 mote = p + FVec3{std::sin(angle) * 0.5f, std::cos(angle * 1.3f) * 0.3f, std::cos(angle) * 0.5f};
                renderer.DrawShape(MeshShape::SPHERE, mote, {0.1f, 0.1f, 0.1f}, {1.0f, 0.9f, 1.0f}, 1.0f);
            }
            renderer.DrawGlow(p, 1.6f, color, 0.45f);
            break;
        }
        case ProjectileKind::SINGULARITY:
        {
            const FVec3 color = GetWeaponDef(WeaponId::SINGULARITY).color;
            if (!projectile.resting)
            {
                renderer.DrawShape(MeshShape::SPHERE, p, {0.4f, 0.4f, 0.4f}, {0.02f, 0.02f, 0.03f}, 0.0f);
                renderer.DrawShape(MeshShape::SPHERE, p, {0.7f, 0.05f, 0.7f}, color, 1.0f, realTime * 6.0f);
                renderer.DrawGlow(p, 1.0f, color, 0.4f);
                break;
            }
            // An open black hole: a dark core, a spinning accretion disc, and debris spiralling in.
            const Float grow = std::min(1.0f, projectile.age * 4.0f + 0.3f);
            const Float core = (1.0f + 0.08f * std::sin(realTime * 20.0f)) * grow;
            renderer.DrawGlow(p, 5.0f * grow, color, 0.25f);
            renderer.DrawShape(MeshShape::SPHERE, p, {core, core, core}, {0.0f, 0.0f, 0.0f}, 0.0f);
            renderer.DrawShape(MeshShape::SPHERE, p, {2.8f * grow, 0.06f, 2.8f * grow}, color, 1.0f,
                               realTime * 3.0f, 0.35f, 0.0f);
            renderer.DrawShape(MeshShape::SPHERE, p, {2.0f * grow, 0.08f, 2.0f * grow}, {0.9f, 0.6f, 1.0f}, 1.0f,
                               -realTime * 4.0f, 0.35f, 0.0f);
            for (int k = 0; k < 14; ++k)
            {
                const Float fk = static_cast<Float>(k);
                const Float phase = std::fmod(realTime * 0.7f + fk * 0.0714f, 1.0f);
                const Float radius = (1.0f - phase) * 6.0f + 0.4f;
                const Float angle = fk * 2.4f + phase * 9.0f;
                const FVec3 mote = p + FVec3{std::sin(angle) * radius, std::sin(fk * 1.7f) * radius * 0.35f,
                                             std::cos(angle) * radius};
                const Float size = 0.06f + 0.1f * phase;
                renderer.DrawShape(MeshShape::CUBE, mote, {size, size, size}, color * (0.5f + phase), 1.0f, angle);
            }
            break;
        }
        case ProjectileKind::CHICKEN:
        {
            // A furious chicken, flapping for its life, with a lit fuse on its back.
            Float yaw = 0.0f;
            Float pitch = 0.0f;
            if (math::GetLength(projectile.velocity) > 0.1f)
            {
                math::GetYawPitchFromDirection(projectile.velocity, yaw, pitch);
            }
            const FVec3 forward = ForwardXZ(yaw);
            const FVec3 right = RightXZ(yaw);
            const FVec3 up{0.0f, 1.0f, 0.0f};
            const FVec3 white{0.97f, 0.95f, 0.9f};
            renderer.DrawShape(MeshShape::SPHERE, p, {0.42f, 0.38f, 0.55f}, white, 0.15f, yaw, pitch * 0.5f);
            const FVec3 head = p + forward * 0.3f + up * 0.22f;
            renderer.DrawShape(MeshShape::SPHERE, head, {0.24f, 0.26f, 0.24f}, white, 0.15f, yaw);
            renderer.DrawShape(MeshShape::CUBE, head + up * 0.15f, {0.05f, 0.1f, 0.14f}, {0.95f, 0.15f, 0.12f}, 0.4f, yaw);
            renderer.DrawShape(MeshShape::CUBE, head + forward * 0.15f, {0.07f, 0.05f, 0.1f}, {1.0f, 0.7f, 0.1f}, 0.4f, yaw);
            renderer.DrawShape(MeshShape::CUBE, head + forward * 0.08f - up * 0.1f, {0.04f, 0.08f, 0.04f}, {0.95f, 0.15f, 0.12f}, 0.4f, yaw);
            const Float flap = std::sin(realTime * 28.0f + seed) * 0.8f;
            for (int k = 0; k < 2; ++k)
            {
                const Float side = k == 0 ? 1.0f : -1.0f;
                const FVec3 wing = p + right * (0.26f * side) + up * (0.05f + 0.1f * flap);
                renderer.DrawShape(MeshShape::CUBE, wing, {0.3f, 0.04f, 0.26f}, white * 0.92f, 0.1f, yaw, 0.0f,
                                   flap * side);
            }
            const FVec3 fuse = p - forward * 0.25f + up * 0.25f;
            renderer.DrawShape(MeshShape::SPHERE, fuse, {0.08f, 0.08f, 0.08f}, {1.0f, 0.8f, 0.3f}, 1.0f);
            renderer.DrawGlow(fuse, 0.5f + 0.2f * std::sin(realTime * 40.0f + seed), {1.0f, 0.6f, 0.2f}, 0.6f);
            break;
        }
        case ProjectileKind::BEE:
        {
            // A fat little bee, wings a blur.
            Float yaw = 0.0f;
            Float pitch = 0.0f;
            if (math::GetLength(projectile.velocity) > 0.1f)
            {
                math::GetYawPitchFromDirection(projectile.velocity, yaw, pitch);
            }
            const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
            renderer.DrawShape(MeshShape::SPHERE, p, {0.14f, 0.14f, 0.22f}, {1.0f, 0.8f, 0.1f}, 0.4f, yaw, pitch);
            renderer.DrawShape(MeshShape::SPHERE, p - forward * 0.03f, {0.145f, 0.145f, 0.05f}, {0.08f, 0.06f, 0.04f}, 0.0f,
                               yaw, pitch);
            renderer.DrawShape(MeshShape::SPHERE, p - forward * 0.08f, {0.12f, 0.12f, 0.04f}, {0.08f, 0.06f, 0.04f}, 0.0f,
                               yaw, pitch);
            const Float flap = std::sin(realTime * 60.0f + seed) * 0.6f;
            for (int k = 0; k < 2; ++k)
            {
                const Float side = k == 0 ? 1.0f : -1.0f;
                renderer.DrawShape(MeshShape::SPHERE, p + RightXZ(yaw) * (0.09f * side) + FVec3{0.0f, 0.07f, 0.0f},
                                   {0.14f, 0.02f, 0.08f}, {0.9f, 0.95f, 1.0f}, 0.5f, yaw, 0.0f, flap * side);
            }
            break;
        }
        case ProjectileKind::ANVIL:
        {
            DrawAnvil(p, seed);
            // A red target ring on the floor below, shrinking as it falls.
            RayHit floor;
            if (world.arena.RayCast(p, {0.0f, -1.0f, 0.0f}, 40.0f, floor))
            {
                const FVec3 spot = p - FVec3{0.0f, floor.distance - 0.03f, 0.0f};
                const Float size = 1.2f + floor.distance * 0.12f;
                renderer.DrawDecal(MeshShape::DISC, spot, {0.0f, 1.0f, 0.0f}, size, 0.0f, {0.0f, 0.0f, 0.0f}, 0.55f);
                renderer.DrawShape(MeshShape::SPHERE, spot, {size * 1.6f, 0.02f, size * 1.6f},
                                   FVec3{1.0f, 0.15f, 0.1f} * (0.6f + 0.4f * std::sin(realTime * 20.0f)), 1.0f);
                renderer.DrawShape(MeshShape::SPHERE, spot + FVec3{0.0f, 0.01f, 0.0f}, {size * 1.3f, 0.025f, size * 1.3f},
                                   {0.08f, 0.05f, 0.05f}, 0.0f);
            }
            break;
        }
        case ProjectileKind::BOWLING:
        {
            // A glossy ball, finger holes rolling round with it.
            const Float roll = projectile.age * 12.0f;
            Float yaw = 0.0f;
            Float pitch = 0.0f;
            if (LengthXZ(projectile.velocity) > 0.1f)
            {
                math::GetYawPitchFromDirection(projectile.velocity, yaw, pitch);
            }
            const FVec3 center = p + FVec3{0.0f, 0.38f, 0.0f};
            const FVec3 color = GetWeaponDef(WeaponId::BOWLING).color;
            renderer.DrawShape(MeshShape::SPHERE, center, {0.76f, 0.76f, 0.76f}, color * 0.45f, 0.1f, yaw, roll, 0.0f,
                               SurfaceStyle{1.0f, 1.0f});
            const FVec3 forward = ForwardXZ(yaw);
            for (int k = 0; k < 3; ++k)
            {
                const Float a = roll + static_cast<Float>(k) * 0.35f;
                const Float side = static_cast<Float>(k - 1) * 0.1f;
                const FVec3 hole = center + forward * (std::sin(a) * 0.36f) + FVec3{0.0f, std::cos(a) * 0.36f, 0.0f} +
                                   RightXZ(yaw) * side;
                renderer.DrawShape(MeshShape::SPHERE, hole, {0.09f, 0.09f, 0.09f}, {0.02f, 0.02f, 0.03f}, 0.0f);
            }
            renderer.DrawGlow(center, 1.0f, color, 0.2f);
            break;
        }
        case ProjectileKind::BUDDY:
        {
            // A little Boomer running on stubby legs.
            Float yaw = 0.0f;
            if (LengthXZ(projectile.velocity) > 0.1f)
            {
                yaw = std::atan2(projectile.velocity.x, projectile.velocity.z);
            }
            const FVec3 forward = ForwardXZ(yaw);
            const FVec3 right = RightXZ(yaw);
            const Float stride = std::sin(realTime * 22.0f + seed) * math::Clamp(LengthXZ(projectile.velocity) / 5.0f, 0.0f, 1.0f);
            const Bool flash = std::sin(realTime * 40.0f) > 0.3f && LengthXZ(projectile.velocity) < 0.5f && projectile.age > 0.6f;
            const FVec3 body = p + FVec3{0.0f, 0.32f, 0.0f};
            renderer.DrawShape(MeshShape::SPHERE, body, {0.5f, 0.46f, 0.5f}, flash ? FVec3{1.0f, 0.2f, 0.1f} : FVec3{0.1f, 0.1f, 0.12f},
                               flash ? 1.0f : 0.0f, yaw, 0.0f, stride * 0.15f);
            renderer.DrawShape(MeshShape::SPHERE, body, {0.51f, 0.07f, 0.51f}, {0.9f, 0.15f, 0.1f}, 0.3f, yaw);
            for (int side = -1; side <= 1; side += 2)
            {
                const Float s = static_cast<Float>(side);
                renderer.DrawShape(MeshShape::SPHERE, body + forward * 0.21f + right * (0.08f * s) + FVec3{0.0f, 0.07f, 0.0f},
                                   {0.08f, 0.08f, 0.05f}, {1.0f, 0.95f, 0.3f}, 1.0f, yaw);
                renderer.DrawShape(MeshShape::CUBE, p + right * (0.11f * s) + forward * (stride * s * 0.12f) + FVec3{0.0f, 0.04f, 0.0f},
                                   {0.08f, 0.07f, 0.13f}, {0.05f, 0.05f, 0.06f}, 0.0f, yaw);
            }
            const FVec3 tip = body + FVec3{0.0f, 0.33f, 0.0f};
            renderer.DrawBeam(body + FVec3{0.0f, 0.2f, 0.0f}, tip, 0.025f, {0.6f, 0.5f, 0.35f}, 0.0f);
            renderer.DrawGlow(tip, 0.3f + 0.15f * std::sin(realTime * 35.0f + seed), {1.0f, 0.55f, 0.15f}, 0.7f);
            break;
        }
        case ProjectileKind::JELLY:
        {
            // A jelly cube, stretched in flight and squashed as it lands.
            const Float stretch = math::Clamp(1.0f + std::fabs(projectile.velocity.y) * 0.025f, 1.0f, 1.35f);
            const Float wide = 1.0f / std::sqrt(stretch);
            Float yaw = 0.0f;
            if (LengthXZ(projectile.velocity) > 0.1f)
            {
                yaw = std::atan2(projectile.velocity.x, projectile.velocity.z);
            }
            const Float edge = 0.75f;
            const FVec3 dims{edge * wide, edge * stretch, edge * wide};
            const FVec3 center = p + FVec3{0.0f, dims.y * 0.5f, 0.0f};
            renderer.DrawShape(MeshShape::CUBE, center, dims, {0.2f, 0.7f, 0.2f}, 0.3f, yaw, 0.0f, 0.0f, SurfaceStyle{1.0f, 1.0f});
            const FVec3 face = center + ForwardXZ(yaw) * (dims.z * 0.5f + 0.01f);
            for (int side = -1; side <= 1; side += 2)
            {
                const FVec3 eye = face + RightXZ(yaw) * (0.16f * static_cast<Float>(side)) + FVec3{0.0f, 0.12f * stretch, 0.0f};
                renderer.DrawShape(MeshShape::SPHERE, eye, {0.2f, 0.2f, 0.06f}, {0.97f, 0.97f, 0.95f}, 0.2f, yaw);
                renderer.DrawShape(MeshShape::SPHERE, eye + ForwardXZ(yaw) * 0.02f, {0.08f, 0.08f, 0.04f}, {0.02f, 0.02f, 0.02f}, 0.0f, yaw);
            }
            renderer.DrawShape(MeshShape::CUBE, face - FVec3{0.0f, 0.12f, 0.0f}, {0.4f, 0.1f, 0.04f}, {0.15f, 0.02f, 0.05f}, 0.0f, yaw);
            renderer.DrawGlow(center, 0.8f, {0.4f, 1.0f, 0.35f}, 0.15f);
            break;
        }
        case ProjectileKind::GRENADE:
        {
            // Blinks faster as the fuse burns down.
            const Float rate = 4.0f + projectile.age * 9.0f;
            const Float blink = std::sin(projectile.age * rate) > 0.2f ? 1.0f : 0.0f;
            const Float tumble = projectile.resting ? 0.0f : projectile.age * 9.0f;
            DrawGrenade(p, tumble + seed, DamageSourceColor(DamageSource::GRENADE), blink);
            break;
        }
        case ProjectileKind::MINE:
        {
            // Your own mines show green; everyone else's are red once armed.
            const Bool own = IsLocal(projectile.owner);
            FVec3 light{1.0f, 0.8f, 0.2f};
            Float blink = 0.6f;
            if (projectile.armed)
            {
                light = own ? FVec3{0.3f, 1.0f, 0.35f} : DamageSourceColor(DamageSource::MINE);
                blink = std::fmod(projectile.age + seed * 0.37f, 1.1f) < 0.18f ? 1.0f : 0.0f;
            }
            DrawMine(p, seed, light, blink);
            break;
        }
        case ProjectileKind::VOMIT:
        {
            // A wobbling glob of green with drips trailing behind it.
            const FVec3 bile{0.5f, 0.85f, 0.15f};
            const Float wobble = 1.0f + 0.15f * std::sin(realTime * 30.0f + static_cast<Float>(projectile.id));
            renderer.DrawShape(MeshShape::SPHERE, p, FVec3{0.42f * wobble, 0.36f / wobble, 0.42f}, bile, 0.35f);
            const FVec3 back = math::GetNormalized(projectile.velocity + FVec3{0.0f, 0.001f, 0.0f}) * -1.0f;
            for (int drip = 1; drip <= 3; ++drip)
            {
                renderer.DrawShape(MeshShape::SPHERE, p + back * (0.28f * static_cast<Float>(drip)),
                                   FVec3{0.2f, 0.2f, 0.2f} * (1.0f - 0.22f * static_cast<Float>(drip)), bile * 0.9f, 0.3f);
            }
            renderer.DrawGlow(p, 0.9f, bile, 0.3f);
            break;
        }
        case ProjectileKind::PEEL:
        {
            // A banana peel: a nub with four flaps, splayed flat on the floor or tumbling in flight.
            const FVec3 color = GetWeaponDef(WeaponId::PEEL).color;
            const Float turn = static_cast<Float>(projectile.id) * 1.37f + (projectile.resting ? 0.0f : realTime * 14.0f);
            const Float splay = projectile.resting ? 0.0f : 0.5f + 0.3f * std::sin(realTime * 20.0f);
            renderer.DrawShape(MeshShape::SPHERE, p + FVec3{0.0f, 0.06f, 0.0f}, {0.16f, 0.12f, 0.16f}, color, 0.25f);
            renderer.DrawShape(MeshShape::CUBE, p + FVec3{0.0f, 0.14f, 0.0f}, {0.04f, 0.06f, 0.04f}, {0.3f, 0.2f, 0.05f}, 0.0f);
            for (int flap = 0; flap < 4; ++flap)
            {
                const Float a = turn + static_cast<Float>(flap) * math::PI * 0.5f + 0.2f * static_cast<Float>(flap % 2);
                const FVec3 out{std::sin(a), 0.0f, std::cos(a)};
                const FVec3 at = p + out * 0.2f + FVec3{0.0f, 0.03f + splay * 0.12f, 0.0f};
                renderer.DrawShape(MeshShape::CUBE, at, {0.11f, 0.035f, 0.3f}, color, 0.25f, a, -splay);
                renderer.DrawShape(MeshShape::CUBE, p + out * 0.36f + FVec3{0.0f, 0.03f + splay * 0.22f, 0.0f},
                                   {0.05f, 0.04f, 0.05f}, {0.35f, 0.22f, 0.06f}, 0.0f, a);
            }
            if (projectile.resting)
            {
                renderer.DrawGlow(p + FVec3{0.0f, 0.1f, 0.0f}, 0.7f, color, 0.2f);
            }
            break;
        }
        default:
        {
            const FVec3 color = GetWeaponDef(WeaponId::NOVA).color;
            const Float pulse = 0.55f + 0.08f * std::sin(realTime * 30.0f + seed);
            renderer.DrawShape(MeshShape::SPHERE, p, {pulse, pulse, pulse}, color, 1.0f);
            renderer.DrawShape(MeshShape::SPHERE, p, {0.3f, 0.3f, 0.3f}, {1.0f, 0.95f, 0.8f}, 1.0f);
            renderer.DrawGlow(p, 1.8f, color, 0.45f);
            break;
        }
        }
    }
}

void GameScene::DrawWorld()
{
    // Lights first: every draw this frame uses them.
    effects.AddLights(renderer);
    for (const Projectile &projectile : world.projectiles)
    {
        // Only glowing shots light the arena; grenades and mines lying around don't.
        if (projectile.kind == ProjectileKind::NOVA)
        {
            renderer.AddLight(DynamicLight{projectile.position, GetWeaponDef(WeaponId::NOVA).color * 1.3f, 7.0f});
        }
        else if (projectile.kind == ProjectileKind::CRICKET)
        {
            renderer.AddLight(DynamicLight{projectile.position, GetWeaponDef(WeaponId::CRICKET).color, 4.0f});
        }
        else if (projectile.kind == ProjectileKind::PEEL && !projectile.resting)
        {
            renderer.AddLight(DynamicLight{projectile.position, GetWeaponDef(WeaponId::PEEL).color, 3.0f});
        }
        else if (projectile.kind == ProjectileKind::GRAV)
        {
            renderer.AddLight(DynamicLight{projectile.position, GetWeaponDef(WeaponId::GRAV).color, 6.0f});
        }
        else if (projectile.kind == ProjectileKind::SINGULARITY && projectile.resting)
        {
            renderer.AddLight(DynamicLight{projectile.position, GetWeaponDef(WeaponId::SINGULARITY).color * 1.5f, 10.0f});
        }
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        if (player.active && player.alive && player.fireFlash > 0.0f)
        {
            renderer.AddLight(DynamicLight{player.renderPosition + FVec3{0.0f, 1.4f, 0.0f},
                                           GetWeaponDef(player.weapon).color * 1.5f, 6.0f});
        }
        if (player.active && player.alive && player.danceTimer > 0.0f)
        {
            const Float hue = realTime * 3.0f;
            renderer.AddLight(DynamicLight{player.renderPosition + FVec3{0.0f, 2.4f, 0.0f},
                                           FVec3{0.5f + 0.5f * std::cos(hue), 0.5f + 0.5f * std::cos(hue + 2.1f),
                                                 0.5f + 0.5f * std::cos(hue + 4.2f)} * 2.0f,
                                           8.0f});
        }
    }
    if (recoil > 0.5f)
    {
        if (const Player *local = LocalPlayer())
        {
            renderer.AddLight(DynamicLight{cameraEye, GetWeaponDef(local->weapon).color * (recoil * 0.8f), 5.0f});
        }
    }
    for (const Monster &monster : world.monsters)
    {
        if (monster.kind == MonsterKind::GAZER)
        {
            const Float charge = math::Clamp(monster.windup / 1.1f, 0.0f, 1.0f);
            renderer.AddLight(DynamicLight{monster.renderPosition, FVec3{1.0f, 0.15f + 0.4f * (1.0f - charge), 0.2f} * (0.8f + 2.0f * charge),
                                           5.0f + 4.0f * charge});
        }
    }
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        if (player.active && player.alive && player.power != PowerKind::NONE)
        {
            renderer.AddLight(DynamicLight{player.renderPosition + FVec3{0.0f, 1.5f, 0.0f}, PowerColor(player.power) * 1.2f, 6.0f});
        }
    }
    renderer.DrawSky();
    renderer.DrawLevel();
    DrawJumpPads();
    DrawPickups();
    DrawDrops();
    DrawHazards();
    DrawMonsters();
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        const Player &player = world.players[i];
        if (!player.active || !player.alive ||
            (IsLocal(i) && thirdPerson < 0.15f && player.power != PowerKind::MAW))
        {
            continue;
        }
        DrawPlayer(player);
    }
    DrawProjectiles();
    // Developer aid for screenshots: EVO_POSES=t shows every emote, the dubstep dance and a
    // plain stance lined up in front of the camera, frozen t seconds in (or looping if t < 0).
    // EVO_CHARACTER=n shows them on character n.
    static const Char *poses = std::getenv("EVO_POSES");
    static const Char *pose_character = std::getenv("EVO_CHARACTER");
    if (poses != nullptr && LocalPlayer() == nullptr)
    {
        const Float fixed = static_cast<Float>(std::atof(poses));
        const FVec3 forward = ForwardXZ(cameraYaw);
        const FVec3 right = RightXZ(cameraYaw);
        for (int k = 0; k < EMOTE_COUNT + 1; ++k)
        {
            Player model;
            model.colorIndex = static_cast<UInt8>(k);
            model.character = pose_character != nullptr ? static_cast<UInt8>(std::atoi(pose_character)) : 0;
            model.weapon = WeaponId::DUBSTEP;
            const Float lane = static_cast<Float>(k) - static_cast<Float>(EMOTE_COUNT) * 0.5f;
            FVec3 spot = cameraEye + forward * 6.5f + right * (lane * 1.7f);
            RayHit floor;
            if (world.arena.RayCast(spot, {0.0f, -1.0f, 0.0f}, 20.0f, floor))
            {
                spot.y -= floor.distance;
            }
            model.renderPosition = spot;
            model.renderYaw = cameraYaw + math::PI;
            model.move.onGround = true;
            if (k < EMOTE_COUNT - 1)
            {
                model.emote = static_cast<Emote>(k + 1);
                const Float duration = EmoteDuration(model.emote);
                model.emoteTime = fixed >= 0.0f ? std::min(fixed, duration - 0.05f) : std::fmod(realTime, duration);
            }
            else if (k == EMOTE_COUNT - 1)
            {
                model.danceTimer = DANCE_SECONDS - (fixed >= 0.0f ? std::min(fixed, DANCE_SECONDS - 0.05f)
                                                                  : std::fmod(realTime, DANCE_SECONDS - 0.05f));
            }
            DrawPlayer(model);
        }
    }
    // EVO_FINISHERS=t shows the three finishers side by side, attacker on the left and victim on
    // the right of each pair, frozen t seconds in (or looping if t < 0).
    static const Char *finishers = std::getenv("EVO_FINISHERS");
    if (finishers != nullptr && LocalPlayer() == nullptr)
    {
        const Float fixed = static_cast<Float>(std::atof(finishers));
        const FVec3 forward = ForwardXZ(cameraYaw);
        const FVec3 right = RightXZ(cameraYaw);
        for (int f = 0; f < FINISHER_COUNT; ++f)
        {
            const auto kind = static_cast<FinisherId>(f);
            const Float duration = FinisherSeconds(kind);
            const Float t = fixed >= 0.0f ? std::min(fixed, duration - 0.02f) : std::fmod(realTime, duration);
            const Float gap = kind == FinisherId::SABER ? 1.5f : kind == FinisherId::PUMP ? 1.35f : 0.95f;
            // Clear of the menu's character showcase in the middle.
            constexpr std::array<Float, FINISHER_COUNT> LANES{-5.2f, -2.2f, 2.8f};
            FVec3 spot = cameraEye + forward * 7.0f + right * LANES[static_cast<size_t>(f)];
            RayHit floor;
            if (world.arena.RayCast(spot, {0.0f, -1.0f, 0.0f}, 20.0f, floor))
            {
                spot.y -= floor.distance;
            }
            Player attacker;
            Player victim;
            attacker.colorIndex = static_cast<UInt8>(f);
            victim.colorIndex = static_cast<UInt8>(f + 5);
            if (pose_character != nullptr)
            {
                attacker.character = victim.character = static_cast<UInt8>(std::atoi(pose_character));
            }
            for (Player *model : {&attacker, &victim})
            {
                model->active = true;
                model->alive = true;
                model->move.onGround = true;
                model->finishTime = t;
                model->finishKind = static_cast<UInt8>(kind);
            }
            attacker.finishVictim = 1;
            victim.finishBy = 0;
            attacker.renderPosition = spot - right * (gap * 0.5f);
            victim.renderPosition = spot + right * (gap * 0.5f);
            previewPartner = &victim;
            DrawPlayer(attacker);
            previewPartner = &attacker;
            DrawPlayer(victim);
            previewPartner = nullptr;
        }
    }
    effects.Draw(renderer);
    DrawViewmodel();
}
} // namespace evo
