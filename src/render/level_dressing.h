#pragma once
#include "game/arena.h"

#include "compiled/warning_off.h"
#include <array>
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace evo
{
// The texture a kit triangle uses: resources/kit/<name>.jpg (and <name>_glow.jpg for lit strips).
enum class KitSlot : UInt8
{
    TRIM1,
    TRIM2,
    TRIM3,
    CABLES,
    PADDED,
    // Flat colours (glass, lights, glowing level trims): the vertex colour, no texture.
    FLAT,
    COUNT
};
constexpr int KIT_SLOT_COUNT = static_cast<int>(KitSlot::COUNT);
[[nodiscard]]
const Char *KitSlotName(KitSlot slot);

struct KitVertex
{
    FVec3 position;
    FVec3 normal;
    Float u = 0.0f;
    Float v = 0.0f;
    // Textured triangles: white, and the level tints them. Flat ones: their colour.
    FVec3 color{1.0f, 1.0f, 1.0f};
    Float glow = 0.0f;
};

// One modular piece of the level kit (tools/import_art.py writes them to resources/kit/pieces.bin).
// Pieces sit on a 4 m grid: floors span x and z from -2 to 2 at y = 0; walls stand on y = 0 along
// x = -2, facing +x into the room, from z = -2 to 2.
struct KitPiece
{
    std::string name;
    std::vector<KitVertex> vertices;
    std::vector<UInt32> indices;
    // Per triangle.
    std::vector<KitSlot> slots;
    FVec3 min;
    FVec3 max;
};

class LevelKit
{
public:
    Bool Load(const std::string &path);
    [[nodiscard]]
    const KitPiece *Find(const std::string &name) const;
    [[nodiscard]]
    Bool IsLoaded() const
    {
        return !pieces.empty();
    }

private:
    std::vector<KitPiece> pieces;
};

// A dressed level: triangles per texture slot, in world space, not yet lit. `color` is the
// albedo tint, `kind` the surface kind the level shader knows (0 flat, 1 textured, 2 glowing).
struct DressedVertex
{
    FVec3 position;
    FVec3 normal;
    Float u = 0.0f;
    Float v = 0.0f;
    FVec3 color;
    Float kind = 1.0f;
};
struct DressedLevel
{
    std::array<std::vector<DressedVertex>, KIT_SLOT_COUNT> vertices;
    std::array<std::vector<UInt32>, KIT_SLOT_COUNT> indices;
};

// Builds the arena's look out of kit pieces: every visible face of every box is covered with
// floor tiles, wall panels, columns or crates that fit it. The boxes stay what the game collides
// with; pieces only poke a few centimetres out of them.
void DressArena(const Arena &arena, const LevelKit &kit, DressedLevel &out);
} // namespace evo
