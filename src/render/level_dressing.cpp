#include "render/level_dressing.h"

#include "utils/logger.h"

#include "compiled/warning_off.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include "compiled/warning_on.h"

namespace evo
{
const Char *KitSlotName(const KitSlot slot)
{
    switch (slot)
    {
    case KitSlot::TRIM1:
        return "trim1";
    case KitSlot::TRIM2:
        return "trim2";
    case KitSlot::TRIM3:
        return "trim3";
    case KitSlot::CABLES:
        return "cables";
    case KitSlot::PADDED:
        return "padded";
    default:
        return "flat";
    }
}

Bool LevelKit::Load(const std::string &path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        LOGERROR("Could not open the level kit %s", path.c_str());
        return false;
    }
    const auto read = [&](void *data, const size_t size)
    {
        file.read(static_cast<Char *>(data), static_cast<std::streamsize>(size));
        return static_cast<Bool>(file);
    };
    Char magic[8];
    UInt32 count = 0;
    if (!read(magic, sizeof(magic)) || std::memcmp(magic, "EVOKIT1", 8) != 0 || !read(&count, sizeof(count)))
    {
        LOGERROR("%s is not a level kit", path.c_str());
        return false;
    }
    pieces.clear();
    pieces.reserve(count);
    for (UInt32 p = 0; p < count; ++p)
    {
        KitPiece piece;
        UInt8 name_length = 0;
        UInt32 vertex_count = 0;
        UInt32 index_count = 0;
        if (!read(&name_length, 1))
        {
            break;
        }
        piece.name.resize(name_length);
        read(piece.name.data(), name_length);
        read(&vertex_count, sizeof(vertex_count));
        std::vector<Float> raw(static_cast<size_t>(vertex_count) * 12);
        read(raw.data(), raw.size() * sizeof(Float));
        read(&index_count, sizeof(index_count));
        piece.indices.resize(index_count);
        read(piece.indices.data(), piece.indices.size() * sizeof(UInt32));
        std::vector<UInt8> slots(index_count / 3);
        if (!read(slots.data(), slots.size()))
        {
            LOGERROR("The level kit %s is cut short", path.c_str());
            return false;
        }
        piece.min = FVec3{1e9f, 1e9f, 1e9f};
        piece.max = FVec3{-1e9f, -1e9f, -1e9f};
        piece.vertices.resize(vertex_count);
        for (UInt32 i = 0; i < vertex_count; ++i)
        {
            const Float *f = &raw[static_cast<size_t>(i) * 12];
            KitVertex &v = piece.vertices[i];
            v.position = FVec3{f[0], f[1], f[2]};
            v.normal = FVec3{f[3], f[4], f[5]};
            v.u = f[6];
            v.v = f[7];
            v.color = FVec3{f[8], f[9], f[10]};
            v.glow = f[11];
            piece.min = FVec3{std::min(piece.min.x, v.position.x), std::min(piece.min.y, v.position.y),
                              std::min(piece.min.z, v.position.z)};
            piece.max = FVec3{std::max(piece.max.x, v.position.x), std::max(piece.max.y, v.position.y),
                              std::max(piece.max.z, v.position.z)};
        }
        piece.slots.reserve(slots.size());
        for (const UInt8 slot : slots)
        {
            piece.slots.push_back(static_cast<KitSlot>(std::min<int>(slot, KIT_SLOT_COUNT - 1)));
        }
        pieces.push_back(std::move(piece));
    }
    LOGINFO("Loaded the level kit: %d pieces", static_cast<int>(pieces.size()));
    return !pieces.empty();
}

const KitPiece *LevelKit::Find(const std::string &name) const
{
    for (const KitPiece &piece : pieces)
    {
        if (piece.name == name)
        {
            return &piece;
        }
    }
    return nullptr;
}

namespace
{
constexpr Float GRID = 4.0f;
// How far wall panels may stand out of the box they cover.
constexpr Float MAX_RELIEF = 0.06f;

// Which pieces each arena is built from.
struct KitStyle
{
    // Floor tiles: the main one, and now and then (one cell in seven) an accent.
    const Char *floor;
    const Char *accent;
    const Char *underside;
    // Wall rows: 1 m, 2 m and 3 m tall panels, and a 2 m crown above a 3 m panel.
    std::vector<const Char *> low;
    std::vector<const Char *> middle;
    std::vector<const Char *> main;
    // Tall walls stack lighter 3 m panels under their crowns.
    std::vector<const Char *> tall;
    const Char *top;
    const Char *column;
    const Char *crate;
};

KitStyle StyleFor(const ArenaId id)
{
    switch (id)
    {
    case ArenaId::FOUNDRY:
        return {"Platform_Metal2", "Platform_X",
                "Platform_Metal",
                {"ShortWall_MetalPlates_Straight", "ShortWall_Triangles_Straight"},
                {"ShortWall_Metal2_Straight", "ShortWall_DarkMetal2_Straight"},
                {"WallBand_Straight", "WallAstra_Straight_Divided"},
                {"WallBand_Straight"},
                "TopPlastic_Straight",
                "Column_Round",
                "Prop_Crate4"};
    case ArenaId::FROSTSPIRE:
        return {"Platform_Metal", "Platform_CenterPlate",
                "Platform_Metal",
                {"ShortWall_Simple1_Straight", "ShortWall_AccentStrip_Straight"},
                {"ShortWall_WhitePlate2_Straight"},
                {"WallAstra_Straight_Flat", "WallAstra_Straight"},
                {"WallAstra_Straight_Flat"},
                "TopAstra_Straight",
                "Column_Simple",
                "Prop_Crate3"};
    case ArenaId::QUARANTINE:
        return {"Platform_Squares", "Platform_Metal2",
                "Platform_Metal",
                {"ShortWall_Simple2_Straight", "ShortWall_DarkPlastic_Straight"},
                {"ShortWall_Band2_Straight", "ShortWall_WhitePlate2_Straight"},
                {"WallAstra_Straight_Flat", "WallBand_Straight"},
                {"WallBand_Straight", "WallAstra_Straight_Flat"},
                "TopSimple_Straight",
                "Column_Round",
                "Prop_Crate4"};
    default:
        return {"Platform_3Plates", "Platform_CenterPlate",
                "Platform_Metal",
                {"ShortWall_AccentStrip_Straight", "ShortWall_Triangles_Straight"},
                {"ShortWall_DarkMetal2_Straight", "ShortWall_Metal2_Straight"},
                {"WallAstra_Straight", "WallAstra_Straight_Divided", "WallAstra_Straight_Flat"},
                {"WallAstra_Straight_Flat", "WallBand_Straight"},
                "TopAstra_Straight",
                "Column_Astra",
                "Prop_Crate3"};
    }
}

UInt32 HashCell(const int a, const int b, const int c)
{
    UInt32 h = static_cast<UInt32>(a) * 73856093u ^ static_cast<UInt32>(b) * 19349663u ^
               static_cast<UInt32>(c) * 83492791u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

template <typename T>
const T &Pick(const std::vector<T> &options, const UInt32 hash)
{
    return options[hash % options.size()];
}

FVec3 Normalized(const FVec3 &v)
{
    const Float length = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return length > 1e-6f ? v * (1.0f / length) : FVec3{0.0f, 1.0f, 0.0f};
}

// Places a piece: world = origin + x_axis * squash(x) + y_axis * y + z_axis * z. The axes are
// orthogonal and carry the scale. `relief` limits how far the piece reaches out along +x past
// `plane_x` (wall panels) and `inset` how far it may sink in behind it.
struct Placement
{
    FVec3 origin;
    FVec3 xAxis;
    FVec3 yAxis;
    FVec3 zAxis;
    Bool squash = false;
    Float planeX = -2.0f;
    Float relief = 1.0f;
    Float inset = 100.0f;
};

FVec3 PlaceNormal(const Placement &place, const FVec3 &n)
{
    const auto inverse_scale = [](const FVec3 &axis)
    {
        const Float squared = axis.x * axis.x + axis.y * axis.y + axis.z * axis.z;
        return squared > 1e-8f ? axis * (1.0f / squared) : axis;
    };
    return Normalized(inverse_scale(place.xAxis) * n.x + inverse_scale(place.yAxis) * n.y +
                      inverse_scale(place.zAxis) * n.z);
}

FVec3 PlacePoint(const Placement &place, const FVec3 &p)
{
    Float x = p.x;
    if (place.squash)
    {
        const Float d = x - place.planeX;
        x = place.planeX + (d > 0.0f ? d * place.relief : std::max(d, -place.inset));
    }
    return place.origin + place.xAxis * x + place.yAxis * p.y + place.zAxis * p.z;
}

// A clip rectangle in two world axes (for floors: x and z).
struct Clip
{
    Bool active = false;
    Float min0 = 0.0f;
    Float max0 = 0.0f;
    Float min1 = 0.0f;
    Float max1 = 0.0f;
};

DressedVertex Lerp(const DressedVertex &a, const DressedVertex &b, const Float t)
{
    DressedVertex v = a;
    v.position = a.position + (b.position - a.position) * t;
    v.normal = Normalized(a.normal + (b.normal - a.normal) * t);
    v.u = a.u + (b.u - a.u) * t;
    v.v = a.v + (b.v - a.v) * t;
    v.color = a.color + (b.color - a.color) * t;
    return v;
}

// Sutherland-Hodgman against the rectangle, in x and z.
std::vector<DressedVertex> ClipPolygon(std::vector<DressedVertex> polygon, const Clip &clip)
{
    const auto clip_edge = [&](const auto &coordinate, const Float limit, const Bool keep_above)
    {
        std::vector<DressedVertex> result;
        for (size_t i = 0; i < polygon.size(); ++i)
        {
            const DressedVertex &a = polygon[i];
            const DressedVertex &b = polygon[(i + 1) % polygon.size()];
            const Float da = keep_above ? coordinate(a) - limit : limit - coordinate(a);
            const Float db = keep_above ? coordinate(b) - limit : limit - coordinate(b);
            if (da >= 0.0f)
            {
                result.push_back(a);
            }
            if ((da >= 0.0f) != (db >= 0.0f))
            {
                result.push_back(Lerp(a, b, da / (da - db)));
            }
        }
        polygon = std::move(result);
    };
    const auto x = [](const DressedVertex &v) { return v.position.x; };
    const auto z = [](const DressedVertex &v) { return v.position.z; };
    clip_edge(x, clip.min0, true);
    if (!polygon.empty())
    {
        clip_edge(x, clip.max0, false);
    }
    if (!polygon.empty())
    {
        clip_edge(z, clip.min1, true);
    }
    if (!polygon.empty())
    {
        clip_edge(z, clip.max1, false);
    }
    return polygon;
}

void Emit(const KitPiece &piece, const Placement &place, const Clip &clip, const FVec3 &tint, DressedLevel &out)
{
    // Each piece vertex is placed once per slot it is used in and shared by its triangles; only
    // triangles the clip cuts get vertices of their own.
    std::vector<UInt32> shared(piece.vertices.size() * KIT_SLOT_COUNT, UINT32_MAX);
    const auto place_vertex = [&](const UInt32 index, const KitSlot slot)
    {
        const KitVertex &kv = piece.vertices[index];
        DressedVertex v;
        v.position = PlacePoint(place, kv.position);
        v.normal = PlaceNormal(place, kv.normal);
        v.u = kv.u;
        v.v = kv.v;
        if (slot == KitSlot::FLAT)
        {
            v.color = kv.color;
            v.kind = kv.glow > 0.5f ? 2.0f : 0.0f;
        }
        else
        {
            v.color = tint;
            v.kind = 1.0f;
        }
        return v;
    };
    const auto inside = [&](const FVec3 &p)
    {
        return p.x >= clip.min0 - 1e-4f && p.x <= clip.max0 + 1e-4f && p.z >= clip.min1 - 1e-4f &&
               p.z <= clip.max1 + 1e-4f;
    };
    for (size_t t = 0; t < piece.slots.size(); ++t)
    {
        const KitSlot slot = piece.slots[t];
        const auto slot_index = static_cast<size_t>(slot);
        auto &vertices = out.vertices[slot_index];
        auto &indices = out.indices[slot_index];
        DressedVertex corners[3];
        Bool whole = true;
        for (size_t c = 0; c < 3; ++c)
        {
            corners[c] = place_vertex(piece.indices[t * 3 + c], slot);
            whole = whole && (!clip.active || inside(corners[c].position));
        }
        if (whole)
        {
            for (size_t c = 0; c < 3; ++c)
            {
                const UInt32 source = piece.indices[t * 3 + c];
                UInt32 &index = shared[source * KIT_SLOT_COUNT + slot_index];
                if (index == UINT32_MAX)
                {
                    index = static_cast<UInt32>(vertices.size());
                    vertices.push_back(corners[c]);
                }
                indices.push_back(index);
            }
            continue;
        }
        std::vector<DressedVertex> polygon = ClipPolygon({corners[0], corners[1], corners[2]}, clip);
        if (polygon.size() < 3)
        {
            continue;
        }
        const auto base = static_cast<UInt32>(vertices.size());
        vertices.insert(vertices.end(), polygon.begin(), polygon.end());
        for (UInt32 i = 1; i + 1 < polygon.size(); ++i)
        {
            indices.insert(indices.end(), {base, base + i, base + i + 1});
        }
    }
}

// A plain quad (for glowing trims, and faces no piece fits).
void EmitQuad(const FVec3 corners[4], const FVec3 &normal, const FVec3 &color, const Float kind, const Float u_size,
              const Float v_size, const KitSlot slot, DressedLevel &out)
{
    auto &vertices = out.vertices[static_cast<size_t>(slot)];
    auto &indices = out.indices[static_cast<size_t>(slot)];
    const auto base = static_cast<UInt32>(vertices.size());
    const Float uv[4][2] = {{0, 0}, {u_size, 0}, {u_size, v_size}, {0, v_size}};
    for (int i = 0; i < 4; ++i)
    {
        DressedVertex v;
        v.position = corners[i];
        v.normal = normal;
        v.u = uv[i][0];
        v.v = uv[i][1];
        v.color = color;
        v.kind = kind;
        vertices.push_back(v);
    }
    indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

Bool Covered(const Arena &arena, const size_t self, const FVec3 &point)
{
    for (size_t i = 0; i < arena.boxes.size(); ++i)
    {
        if (i != self && arena.boxes[i].glow == 0.0f && primitive::Contains(arena.boxes[i].bounds, point))
        {
            return true;
        }
    }
    return false;
}

// Whether a face can be seen: not pointing out of the arena, not buried in another box.
Bool FaceVisible(const Arena &arena, const size_t self, const FVec3 corners[4], const FVec3 &normal)
{
    const primitive::AxisAlignedBox &floor = arena.bounds;
    FVec3 center{0, 0, 0};
    for (int i = 0; i < 4; ++i)
    {
        center = center + corners[i] * 0.25f;
    }
    if (normal.y < -0.5f && arena.boxes[self].bounds.min.y <= floor.min.y + 0.01f)
    {
        return false;
    }
    const FVec3 outside = center + normal * 0.5f;
    if (outside.x < floor.min.x || outside.x > floor.max.x || outside.z < floor.min.z || outside.z > floor.max.z)
    {
        return false;
    }
    if (!Covered(arena, self, center + normal * 0.01f))
    {
        return true;
    }
    for (int i = 0; i < 4; ++i)
    {
        const FVec3 near_corner = corners[i] + (center - corners[i]) * 0.02f;
        if (!Covered(arena, self, near_corner + normal * 0.01f))
        {
            return true;
        }
    }
    return false;
}

// A part of a box face, in the face's own coordinates (u along it, v up it).
struct FaceRect
{
    Float u0;
    Float u1;
    Float v0;
    Float v1;
};

// What is left of each rect after taking `cut` out of it.
std::vector<FaceRect> Subtract(const std::vector<FaceRect> &rects, const FaceRect &cut)
{
    std::vector<FaceRect> result;
    for (const FaceRect &r : rects)
    {
        if (cut.u1 <= r.u0 + 1e-3f || cut.u0 >= r.u1 - 1e-3f || cut.v1 <= r.v0 + 1e-3f || cut.v0 >= r.v1 - 1e-3f)
        {
            result.push_back(r);
            continue;
        }
        if (cut.u0 > r.u0)
        {
            result.push_back({r.u0, cut.u0, r.v0, r.v1});
        }
        if (cut.u1 < r.u1)
        {
            result.push_back({cut.u1, r.u1, r.v0, r.v1});
        }
        const Float u0 = std::max(r.u0, cut.u0);
        const Float u1 = std::min(r.u1, cut.u1);
        if (cut.v0 > r.v0)
        {
            result.push_back({u0, u1, r.v0, cut.v0});
        }
        if (cut.v1 < r.v1)
        {
            result.push_back({u0, u1, cut.v1, r.v1});
        }
    }
    // Slivers are not worth a panel.
    result.erase(std::remove_if(result.begin(), result.end(),
                                [](const FaceRect &r) { return r.u1 - r.u0 < 0.05f || r.v1 - r.v0 < 0.05f; }),
                 result.end());
    return result;
}

// Floor tiles (or, upside down, ceiling plates) over a horizontal face, on the world's 4 m grid.
void DressHorizontal(const KitStyle &style, const LevelKit &kit, const primitive::AxisAlignedBox &bounds,
                     const Bool up, const FVec3 &tint, DressedLevel &out)
{
    const Float y = up ? bounds.max.y : bounds.min.y;
    const int x0 = static_cast<int>(std::floor(bounds.min.x / GRID));
    const int x1 = static_cast<int>(std::ceil(bounds.max.x / GRID));
    const int z0 = static_cast<int>(std::floor(bounds.min.z / GRID));
    const int z1 = static_cast<int>(std::ceil(bounds.max.z / GRID));
    Clip clip{true, bounds.min.x, bounds.max.x, bounds.min.z, bounds.max.z};
    const int level = static_cast<int>(std::round(y * 4.0f));
    for (int cx = x0; cx < x1; ++cx)
    {
        for (int cz = z0; cz < z1; ++cz)
        {
            const UInt32 hash = HashCell(cx, level, cz);
            const KitPiece *piece = kit.Find(!up ? style.underside : (hash >> 16) % 7 == 0 ? style.accent : style.floor);
            if (piece == nullptr)
            {
                continue;
            }
            // A quarter turn now and then breaks up the pattern.
            const int turns = static_cast<int>((hash >> 8) % 4);
            FVec3 x_axis{1, 0, 0};
            FVec3 z_axis{0, 0, 1};
            for (int t = 0; t < turns; ++t)
            {
                x_axis = FVec3{x_axis.z, 0.0f, -x_axis.x};
                z_axis = FVec3{z_axis.z, 0.0f, -z_axis.x};
            }
            Placement place;
            place.origin = FVec3{(static_cast<Float>(cx) + 0.5f) * GRID, y, (static_cast<Float>(cz) + 0.5f) * GRID};
            place.xAxis = x_axis;
            // Upside down: turned half a turn about x, which keeps the winding.
            place.yAxis = FVec3{0.0f, up ? 1.0f : -1.0f, 0.0f};
            place.zAxis = up ? z_axis : z_axis * -1.0f;
            Emit(*piece, place, clip, tint, out);
        }
    }
}

// Wall panels over a vertical face: rows stacked to its height, each row as many panels as fit.
void DressVertical(const KitStyle &style, const LevelKit &kit, const FVec3 &origin, const FVec3 &along,
                   const Float width, const Float height, const FVec3 &normal, const Float thickness,
                   const FVec3 &tint, DressedLevel &out)
{
    struct Row
    {
        const Char *piece;
        // The piece's own height and where it starts in its model (top pieces start at 3 m).
        Float pieceHeight;
        Float pieceBase;
        Float height;
    };
    const UInt32 seed = HashCell(static_cast<int>(std::round(origin.x * 2.0f)),
                                 static_cast<int>(std::round(origin.y * 2.0f)),
                                 static_cast<int>(std::round(origin.z * 2.0f)));
    std::vector<Row> rows;
    if (height <= 1.4f)
    {
        rows.push_back({Pick(style.low, seed), 1.0f, 0.0f, height});
    }
    else if (height <= 2.4f)
    {
        rows.push_back({Pick(style.middle, seed), 2.0f, 0.0f, height});
    }
    else if (height <= 3.8f)
    {
        rows.push_back({Pick(style.main, seed), 3.0f, 0.0f, height});
    }
    else
    {
        const int stacks = std::max(1, static_cast<int>(std::round(height / 5.0f)));
        const Float scale = height / (5.0f * static_cast<Float>(stacks));
        for (int s = 0; s < stacks; ++s)
        {
            rows.push_back({Pick(style.tall, seed + static_cast<UInt32>(s)), 3.0f, 0.0f, 3.0f * scale});
            rows.push_back({style.top, 2.0f, 3.0f, 2.0f * scale});
        }
    }
    const int segments = std::max(1, static_cast<int>(std::round(width / GRID)));
    const Float segment = width / static_cast<Float>(segments);
    // Piece x runs into the room (the face's normal), z along the face: z = x cross y keeps it
    // right-handed, so `along` must be normal cross up.
    Float bottom = 0.0f;
    for (const Row &row : rows)
    {
        const KitPiece *piece = kit.Find(row.piece);
        if (piece != nullptr)
        {
            const Float relief = std::max(piece->max.x + 2.0f, 0.0f);
            for (int s = 0; s < segments; ++s)
            {
                Placement place;
                place.squash = true;
                place.relief = relief > MAX_RELIEF ? MAX_RELIEF / relief : 1.0f;
                place.inset = std::max(0.0f, std::min(0.5f * thickness - 0.02f, 1.0f));
                place.xAxis = normal;
                place.yAxis = FVec3{0.0f, row.height / row.pieceHeight, 0.0f};
                place.zAxis = along * (segment / GRID);
                const FVec3 center = origin + along * ((static_cast<Float>(s) + 0.5f) * segment);
                // Piece x = -2 lands on the face; piece y = pieceBase lands on the row's bottom.
                place.origin = center + normal * 2.0f +
                               FVec3{0.0f, bottom - row.pieceBase * place.yAxis.y, 0.0f};
                Emit(*piece, place, Clip{}, tint, out);
            }
        }
        bottom += row.height;
    }
}

// Maps a piece's bounds onto a box (columns and crates).
void DressFitted(const KitPiece &piece, const primitive::AxisAlignedBox &bounds, const FVec3 &tint, DressedLevel &out)
{
    const FVec3 size = piece.max - piece.min;
    const FVec3 target = bounds.max - bounds.min;
    Placement place;
    place.xAxis = FVec3{target.x / std::max(size.x, 1e-3f), 0.0f, 0.0f};
    place.yAxis = FVec3{0.0f, target.y / std::max(size.y, 1e-3f), 0.0f};
    place.zAxis = FVec3{0.0f, 0.0f, target.z / std::max(size.z, 1e-3f)};
    place.origin = bounds.min - FVec3{piece.min.x * place.xAxis.x, piece.min.y * place.yAxis.y,
                                      piece.min.z * place.zAxis.z};
    Emit(piece, place, Clip{}, tint, out);
}
} // namespace

void DressArena(const Arena &arena, const LevelKit &kit, DressedLevel &out)
{
    for (int s = 0; s < KIT_SLOT_COUNT; ++s)
    {
        out.vertices[static_cast<size_t>(s)].clear();
        out.indices[static_cast<size_t>(s)].clear();
    }
    const KitStyle style = StyleFor(arena.id);
    for (size_t index = 0; index < arena.boxes.size(); ++index)
    {
        const ArenaBox &box = arena.boxes[index];
        const FVec3 &a = box.bounds.min;
        const FVec3 &b = box.bounds.max;
        const FVec3 size = b - a;
        struct Face
        {
            FVec3 origin;
            FVec3 u;
            FVec3 v;
            FVec3 normal;
        };
        // u runs along the face (normal cross up for the sides), v up the face.
        const Face faces[6] = {
            {{b.x, a.y, a.z}, {0, 0, size.z}, {0, size.y, 0}, {1, 0, 0}},
            {{a.x, a.y, b.z}, {0, 0, -size.z}, {0, size.y, 0}, {-1, 0, 0}},
            {{a.x, b.y, a.z}, {0, 0, size.z}, {size.x, 0, 0}, {0, 1, 0}},
            {{a.x, a.y, a.z}, {size.x, 0, 0}, {0, 0, size.z}, {0, -1, 0}},
            {{b.x, a.y, b.z}, {-size.x, 0, 0}, {0, size.y, 0}, {0, 0, 1}},
            {{a.x, a.y, a.z}, {size.x, 0, 0}, {0, size.y, 0}, {0, 0, -1}},
        };
        if (box.glow > 0.0f)
        {
            // Glowing strips stay plain light.
            for (const Face &face : faces)
            {
                const FVec3 corners[4] = {face.origin, face.origin + face.u, face.origin + face.u + face.v,
                                          face.origin + face.v};
                if (FaceVisible(arena, index, corners, face.normal))
                {
                    const FVec3 quad[4] = {corners[0], corners[1], corners[2], corners[3]};
                    // Side faces were listed counter-clockwise seen from inside: flip them.
                    const Bool flip = face.normal.y == 0.0f;
                    const FVec3 ordered[4] = {quad[0], flip ? quad[3] : quad[1], quad[2], flip ? quad[1] : quad[3]};
                    EmitQuad(ordered, face.normal, box.color, 2.0f, 1.0f, 1.0f, KitSlot::FLAT, out);
                }
            }
            continue;
        }
        const FVec3 tint = box.color;
        const Float footprint = std::max(size.x, size.z);
        // Slim, tall boxes are columns; small ones crates.
        if (footprint <= 1.3f && size.y >= 2.0f)
        {
            if (const KitPiece *column = kit.Find(style.column))
            {
                DressFitted(*column, box.bounds, tint, out);
                continue;
            }
        }
        if (footprint <= 2.2f && size.y <= 2.2f && size.y >= 0.6f && std::min(size.x, size.z) >= 0.6f &&
            a.y >= arena.bounds.min.y + 0.5f - 1.0f)
        {
            if (const KitPiece *crate = kit.Find(style.crate))
            {
                DressFitted(*crate, box.bounds, tint, out);
                continue;
            }
        }
        for (const Face &face : faces)
        {
            const FVec3 corners[4] = {face.origin, face.origin + face.u, face.origin + face.u + face.v,
                                      face.origin + face.v};
            if (!FaceVisible(arena, index, corners, face.normal))
            {
                continue;
            }
            // Where an earlier box has a face in the same plane facing the same way (stair steps
            // standing side by side), that box dresses it: two would flicker against each other.
            const Float u_length = math::GetLength(face.u);
            const Float v_length = math::GetLength(face.v);
            const FVec3 u_dir = face.u * (1.0f / std::max(u_length, 1e-4f));
            const FVec3 v_dir = face.v * (1.0f / std::max(v_length, 1e-4f));
            const Float plane = math::GetDotProduct(face.origin, face.normal);
            std::vector<FaceRect> rects{{0.0f, u_length, 0.0f, v_length}};
            for (size_t other = 0; other < index && !rects.empty(); ++other)
            {
                const ArenaBox &o = arena.boxes[other];
                if (o.glow > 0.0f)
                {
                    continue;
                }
                // The other box's face on this side: its extreme along the normal.
                const FVec3 &far_corner = face.normal.x + face.normal.y + face.normal.z > 0.0f ? o.bounds.max : o.bounds.min;
                if (std::abs(math::GetDotProduct(far_corner, face.normal) - plane) > 1e-3f)
                {
                    continue;
                }
                const Float a0 = math::GetDotProduct(o.bounds.min - face.origin, u_dir);
                const Float a1 = math::GetDotProduct(o.bounds.max - face.origin, u_dir);
                const Float b0 = math::GetDotProduct(o.bounds.min - face.origin, v_dir);
                const Float b1 = math::GetDotProduct(o.bounds.max - face.origin, v_dir);
                rects = Subtract(rects, {std::min(a0, a1), std::max(a0, a1), std::min(b0, b1), std::max(b0, b1)});
            }
            for (const FaceRect &r : rects)
            {
                const FVec3 start = face.origin + u_dir * r.u0 + v_dir * r.v0;
                if (std::abs(face.normal.y) > 0.5f)
                {
                    const FVec3 end = face.origin + u_dir * r.u1 + v_dir * r.v1;
                    primitive::AxisAlignedBox part = box.bounds;
                    part.min.x = std::min(start.x, end.x);
                    part.max.x = std::max(start.x, end.x);
                    part.min.z = std::min(start.z, end.z);
                    part.max.z = std::max(start.z, end.z);
                    DressHorizontal(style, kit, part, face.normal.y > 0.0f, tint, out);
                }
                else
                {
                    const Float thickness = std::abs(face.normal.x) > 0.5f ? size.x : size.z;
                    DressVertical(style, kit, start, u_dir, r.u1 - r.u0, r.v1 - r.v0, face.normal, thickness, tint,
                                  out);
                }
            }
        }
    }
}
} // namespace evo
