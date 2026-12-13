#include "render/scene_renderer.h"

#include "graphics/renderer.h"
#include "graphics/transform.h"
#include "graphics/vertex_layout.h"
#include "math/evogine_math.h"
#include "resource/asset_manager.h"
#include "resource/material.h"
#include "resource/mesh.h"
#include "resource/shader_program.h"
#include "resource/texture.h"
#include "utils/logger.h"

#include "compiled/warning_off.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <string>
#include <unordered_map>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
// Vertex: position (3), normal (3), color (4: albedo rgb, surface code), bake (4: static light rgb, sun),
// uv (2, level textures). The surface code is the surface kind (0 plain, 1 textured, 2 glowing)
// plus 0.98 * ambient occlusion.
constexpr int FLOATS_PER_VERTEX = 16;
constexpr Float NEAR_PLANE = 0.05f;
constexpr Float FAR_PLANE = 450.0f;
constexpr Float SKY_SCALE = 250.0f;
constexpr Float BAKE_CELL = 1.5f;
constexpr int MAX_STATIC_LIGHTS = 4;
constexpr int LIGHT_SLOTS = SceneRenderer::MAX_DYNAMIC_LIGHTS + MAX_STATIC_LIGHTS;

constexpr Float MODE_OBJECT = 0.0f;
constexpr Float MODE_SKY = 1.0f;
constexpr Float MODE_GLOW = 2.0f;
constexpr Float MODE_SHADE = 3.0f;
constexpr Float MODE_LEVEL = 4.0f;

struct Vertex
{
    FVec3 position;
    FVec3 normal;
    FVec3 color;
    Float code = 0.98f;
    FVec3 light;
    Float sun = 1.0f;
    Float u = 0.0f;
    Float v = 0.0f;
};

void Push(std::vector<Float> &vertices, const Vertex &v)
{
    vertices.insert(vertices.end(), {v.position.x, v.position.y, v.position.z, v.normal.x, v.normal.y,
                                     v.normal.z, v.color.x, v.color.y, v.color.z, v.code, v.light.x,
                                     v.light.y, v.light.z, v.sun, v.u, v.v});
}

UInt32 VertexCount(const std::vector<Float> &vertices)
{
    return static_cast<UInt32>(vertices.size() / FLOATS_PER_VERTEX);
}

void AppendQuad(std::vector<Float> &vertices, std::vector<UInt32> &indices, const FVec3 corners[4],
                const FVec3 &normal, const FVec3 &color)
{
    const UInt32 base = VertexCount(vertices);
    for (int i = 0; i < 4; ++i)
    {
        Push(vertices, Vertex{corners[i], normal, color});
    }
    indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

void AppendUnitCube(std::vector<Float> &vertices, std::vector<UInt32> &indices)
{
    const FVec3 a{-0.5f, -0.5f, -0.5f};
    const FVec3 b{0.5f, 0.5f, 0.5f};
    const FVec3 px[4] = {{b.x, a.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {b.x, a.y, b.z}};
    const FVec3 nx[4] = {{a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}, {a.x, a.y, a.z}};
    const FVec3 py[4] = {{a.x, b.y, a.z}, {a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}};
    const FVec3 ny[4] = {{a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}};
    const FVec3 pz[4] = {{b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, {a.x, a.y, b.z}};
    const FVec3 nz[4] = {{a.x, a.y, a.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, {b.x, a.y, a.z}};
    const FVec3 white{1, 1, 1};
    AppendQuad(vertices, indices, px, {1, 0, 0}, white);
    AppendQuad(vertices, indices, nx, {-1, 0, 0}, white);
    AppendQuad(vertices, indices, py, {0, 1, 0}, white);
    AppendQuad(vertices, indices, ny, {0, -1, 0}, white * 0.85f);
    AppendQuad(vertices, indices, pz, {0, 0, 1}, white);
    AppendQuad(vertices, indices, nz, {0, 0, -1}, white);
}

Float Hash(const Float x)
{
    const Float s = std::sin(x * 12.9898f) * 43758.5453f;
    return s - std::floor(s);
}

// A sphere whose radius is nudged per vertex so it looks like a lumpy chunk.
void AppendSphere(std::vector<Float> &vertices, std::vector<UInt32> &indices, const Float lumpiness,
                  const int stacks, const int slices)
{
    const UInt32 base = VertexCount(vertices);
    for (int stack = 0; stack <= stacks; ++stack)
    {
        const Float phi = math::PI * static_cast<Float>(stack) / static_cast<Float>(stacks);
        for (int slice = 0; slice <= slices; ++slice)
        {
            const Float theta = 2.0f * math::PI * static_cast<Float>(slice % slices) / static_cast<Float>(slices);
            const FVec3 normal{std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta)};
            const Float key = static_cast<Float>((stack == 0 || stack == stacks) ? stack * 100 : stack * 100 + slice % slices);
            const Float radius = 0.5f * (1.0f - lumpiness + lumpiness * 2.0f * Hash(key + 1.7f));
            Push(vertices, Vertex{normal * radius, normal, {1, 1, 1}});
        }
    }
    for (int stack = 0; stack < stacks; ++stack)
    {
        for (int slice = 0; slice < slices; ++slice)
        {
            const auto a = base + static_cast<UInt32>(stack * (slices + 1) + slice);
            const auto b = static_cast<UInt32>(a + slices + 1);
            indices.insert(indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
}

// A flat, irregular splat in the XZ plane. The red channel fades from 1 in the middle to 0 at
// the rim (the shadow shading uses it for a soft edge).
void AppendDisc(std::vector<Float> &vertices, std::vector<UInt32> &indices, const FVec3 &center,
                const Float radius, const Float seed, const Float wobble)
{
    constexpr int SEGMENTS = 22;
    const UInt32 base = VertexCount(vertices);
    Push(vertices, Vertex{center, {0, 1, 0}, {1, 1, 1}});
    const Float phase_a = Hash(seed) * 6.28f;
    const Float phase_b = Hash(seed + 3.1f) * 6.28f;
    for (int i = 0; i < SEGMENTS; ++i)
    {
        const Float angle = 2.0f * math::PI * static_cast<Float>(i) / SEGMENTS;
        const Float r = radius * (1.0f + wobble * (0.22f * std::sin(3.0f * angle + phase_a) +
                                                   0.14f * std::sin(7.0f * angle + phase_b) +
                                                   0.10f * (Hash(seed + static_cast<Float>(i)) - 0.5f)));
        Push(vertices, Vertex{center + FVec3{std::cos(angle) * r, 0.0f, std::sin(angle) * r}, {0, 1, 0}, {0, 0, 0}});
    }
    for (int i = 0; i < SEGMENTS; ++i)
    {
        indices.insert(indices.end(), {base, base + 1 + static_cast<UInt32>((i + 1) % SEGMENTS),
                                       base + 1 + static_cast<UInt32>(i)});
    }
}

void AppendSplat(std::vector<Float> &vertices, std::vector<UInt32> &indices, const Float seed)
{
    AppendDisc(vertices, indices, {0, 0, 0}, 0.36f, seed, 1.0f);
    const int droplets = 4 + static_cast<int>(Hash(seed + 9.0f) * 4.0f);
    for (int i = 0; i < droplets; ++i)
    {
        const Float angle = Hash(seed + 20.0f + static_cast<Float>(i)) * 6.28f;
        const Float distance = 0.38f + Hash(seed + 40.0f + static_cast<Float>(i)) * 0.14f;
        const Float size = 0.03f + Hash(seed + 60.0f + static_cast<Float>(i)) * 0.06f;
        AppendDisc(vertices, indices, FVec3{std::cos(angle), 0.0f, std::sin(angle)} * distance, size,
                   seed + static_cast<Float>(i), 0.4f);
    }
}

Quat AlignUpTo(const FVec3 &normal)
{
    if (normal.y > 0.5f)
    {
        return Quat::GetIdentity();
    }
    if (normal.y < -0.5f)
    {
        return math::GetAngleAxis(math::PI, FVec3{1, 0, 0});
    }
    if (std::fabs(normal.x) > 0.5f)
    {
        return math::GetAngleAxis(normal.x > 0.0f ? -math::PI * 0.5f : math::PI * 0.5f, FVec3{0, 0, 1});
    }
    return math::GetAngleAxis(normal.z > 0.0f ? math::PI * 0.5f : -math::PI * 0.5f, FVec3{1, 0, 0});
}

graphics::Transform MakeTransform(const FVec3 &position, const FVec3 &scale, const Quat &rotation)
{
    graphics::Transform transform;
    transform.worldPosition = position;
    transform.worldScale = scale;
    transform.worldRotation = rotation;
    return transform;
}

// ---- Light baking --------------------------------------------------------------------------

Bool InsideSolid(const Arena &arena, const FVec3 &point)
{
    for (const ArenaBox &box : arena.boxes)
    {
        if (box.glow == 0.0f && primitive::Contains(box.bounds, point))
        {
            return true;
        }
    }
    return false;
}

Bool Occluded(const Arena &arena, const FVec3 &origin, const FVec3 &direction, const Float max_distance)
{
    for (const ArenaBox &box : arena.boxes)
    {
        if (box.glow > 0.0f)
        {
            continue;
        }
        Float distance = 0.0f;
        FVec3 normal;
        if (primitive::IntersectRay(box.bounds, origin, direction, max_distance, distance, normal) &&
            distance < max_distance && !primitive::Contains(box.bounds, origin))
        {
            return true;
        }
    }
    return false;
}

struct FaceFrame
{
    FVec3 normal;
    FVec3 u;
    FVec3 v;
};

Float BakeOcclusion(const Arena &arena, const FVec3 &p, const FaceFrame &frame)
{
    int hits = 0;
    int samples = 0;
    for (const Float reach : {0.5f, 1.3f})
    {
        for (const Float su : {-1.0f, 1.0f})
        {
            for (const Float sv : {-1.0f, 1.0f})
            {
                const FVec3 q = p + frame.normal * (reach * 0.6f) + frame.u * (su * reach) + frame.v * (sv * reach);
                hits += InsideSolid(arena, q) ? 1 : 0;
                ++samples;
            }
        }
        hits += InsideSolid(arena, p + frame.normal * (reach * 1.4f)) ? 1 : 0;
        ++samples;
    }
    const Float occlusion = static_cast<Float>(hits) / static_cast<Float>(samples);
    return math::Clamp(1.0f - occlusion * 0.9f, 0.15f, 1.0f);
}

Float BakeSun(const Arena &arena, const FVec3 &p, const FVec3 &normal, const FVec3 &sun)
{
    if (math::GetDotProduct(normal, sun) <= 0.0f)
    {
        return 0.0f;
    }
    // A few slightly spread rays give a soft shadow edge.
    const FVec3 side = math::GetNormalized(math::GetCrossProduct(sun, FVec3{0.0f, 1.0f, 0.001f}));
    const FVec3 up = math::GetCrossProduct(side, sun);
    const FVec3 origin = p + normal * 0.04f;
    Float lit = 0.0f;
    const FVec3 offsets[4] = {side * 0.035f, side * -0.035f, up * 0.035f, up * -0.035f};
    for (const FVec3 &offset : offsets)
    {
        lit += Occluded(arena, origin, math::GetNormalized(sun + offset), 120.0f) ? 0.0f : 0.25f;
    }
    return lit;
}

FVec3 BakeLights(const Arena &arena, const FVec3 &p, const FVec3 &normal)
{
    FVec3 total{0.0f, 0.0f, 0.0f};
    const FVec3 origin = p + normal * 0.04f;
    for (const ArenaLight &light : arena.lights)
    {
        const FVec3 to_light = light.position - origin;
        const Float distance = math::GetLength(to_light);
        if (distance >= light.radius || distance < 1e-3f)
        {
            continue;
        }
        const FVec3 direction = to_light * (1.0f / distance);
        const Float facing = math::GetDotProduct(normal, direction);
        if (facing <= 0.0f)
        {
            continue;
        }
        const Float falloff = 1.0f - (distance * distance) / (light.radius * light.radius);
        if (Occluded(arena, origin, direction, distance - 0.05f))
        {
            continue;
        }
        total = total + light.color * (facing * falloff * falloff * 1.4f);
    }
    return total;
}

// Splits triangles until no edge is longer than the bake cell, so the per-vertex lighting has
// enough points to follow shadows across big kit panels.
void Subdivide(std::vector<DressedVertex> &vertices, std::vector<UInt32> &indices)
{
    // Triangles sharing an edge share its midpoint.
    std::unordered_map<UInt64, UInt32> midpoints;
    const auto midpoint = [&](const UInt32 a, const UInt32 b)
    {
        const UInt64 key = static_cast<UInt64>(std::min(a, b)) << 32 | std::max(a, b);
        if (const auto found = midpoints.find(key); found != midpoints.end())
        {
            return found->second;
        }
        const DressedVertex &va = vertices[a];
        const DressedVertex &vb = vertices[b];
        DressedVertex m = va;
        m.position = (va.position + vb.position) * 0.5f;
        m.normal = math::GetNormalized(va.normal + vb.normal);
        m.u = (va.u + vb.u) * 0.5f;
        m.v = (va.v + vb.v) * 0.5f;
        m.color = (va.color + vb.color) * 0.5f;
        vertices.push_back(m);
        midpoints.emplace(key, static_cast<UInt32>(vertices.size() - 1));
        return static_cast<UInt32>(vertices.size() - 1);
    };
    for (int pass = 0; pass < 6; ++pass)
    {
        std::vector<UInt32> next;
        next.reserve(indices.size());
        Bool split = false;
        for (size_t t = 0; t + 2 < indices.size(); t += 3)
        {
            const UInt32 c[3] = {indices[t], indices[t + 1], indices[t + 2]};
            int longest = -1;
            Float longest_length = BAKE_CELL * BAKE_CELL;
            for (int e = 0; e < 3; ++e)
            {
                const FVec3 d = vertices[c[(e + 1) % 3]].position - vertices[c[e]].position;
                const Float length = math::GetDotProduct(d, d);
                if (length > longest_length)
                {
                    longest_length = length;
                    longest = e;
                }
            }
            if (longest < 0)
            {
                next.insert(next.end(), {c[0], c[1], c[2]});
                continue;
            }
            split = true;
            const UInt32 a = c[longest];
            const UInt32 b = c[(longest + 1) % 3];
            const UInt32 o = c[(longest + 2) % 3];
            const UInt32 m = midpoint(a, b);
            next.insert(next.end(), {a, m, o, m, b, o});
        }
        indices.swap(next);
        if (!split)
        {
            break;
        }
    }
}

// Lights the dressed level's vertices: ambient occlusion, sun and static lights, cached by
// position and facing so the many vertices of nearby small pieces share the work.
void BakeDressed(const Arena &arena, const std::vector<DressedVertex> &dressed, std::vector<Float> &out,
                 std::unordered_map<UInt64, Vertex> &cache)
{
    const FVec3 sun = math::GetNormalized(arena.theme.sunDirection);
    out.clear();
    out.reserve(dressed.size() * FLOATS_PER_VERTEX);
    for (const DressedVertex &d : dressed)
    {
        Vertex vertex{d.position, d.normal, d.color};
        vertex.u = d.u;
        vertex.v = d.v;
        if (d.kind > 1.5f)
        {
            vertex.code = 2.0f + 0.98f;
            vertex.light = {0, 0, 0};
            vertex.sun = 1.0f;
            Push(out, vertex);
            continue;
        }
        const auto quantize = [](const Float value, const Float step)
        { return static_cast<UInt64>(static_cast<Int64>(std::floor(value / step + 0.5f)) & 0xFFF); };
        const UInt64 key = quantize(d.position.x, 0.5f) | quantize(d.position.y, 0.5f) << 12 |
                           quantize(d.position.z, 0.5f) << 24 | quantize(d.normal.x, 0.5f) << 36 |
                           quantize(d.normal.y, 0.5f) << 44 | quantize(d.normal.z, 0.5f) << 52;
        auto found = cache.find(key);
        if (found == cache.end())
        {
            Vertex baked;
            const FVec3 helper = std::abs(d.normal.y) < 0.9f ? FVec3{0, 1, 0} : FVec3{1, 0, 0};
            const FVec3 u = math::GetNormalized(math::GetCrossProduct(helper, d.normal));
            const FaceFrame frame{d.normal, u, math::GetCrossProduct(d.normal, u)};
            // Probe a hair in front of the surface: kit pieces may sit just inside their box.
            const FVec3 probe = d.position + d.normal * 0.07f;
            baked.code = 0.98f * BakeOcclusion(arena, probe, frame);
            baked.sun = BakeSun(arena, probe, d.normal, sun);
            baked.light = BakeLights(arena, probe, d.normal);
            found = cache.emplace(key, baked).first;
        }
        vertex.code = d.kind + found->second.code;
        vertex.sun = found->second.sun;
        vertex.light = found->second.light;
        Push(out, vertex);
    }
}
} // namespace

resource::Mesh *SceneRenderer::CreateMesh(
    const std::vector<Float> &vertices, const std::vector<UInt32> &indices
)
{
    const VertexLayout layout({
        VertexAttribute{VertexAttribute::Semantic::Position, VertexAttribute::Type::Float3},
        VertexAttribute{VertexAttribute::Semantic::Normal, VertexAttribute::Type::Float3},
        VertexAttribute{VertexAttribute::Semantic::Tangent, VertexAttribute::Type::Float4},
        VertexAttribute{VertexAttribute::Semantic::Color, VertexAttribute::Type::Float4},
        VertexAttribute{VertexAttribute::Semantic::UV, VertexAttribute::Type::Float2},
    });
    return graphics::Renderer::GetInstance()->SetupMesh(
        reinterpret_cast<const Byte *>(vertices.data()),
        static_cast<UInt32>(vertices.size() * sizeof(Float)),
        reinterpret_cast<const Byte *>(indices.data()), static_cast<UInt32>(indices.size()),
        graphics::IndexType::UnsignedInt, layout
    );
}

SceneRenderer::SceneRenderer() = default;
SceneRenderer::~SceneRenderer() = default;

Bool SceneRenderer::Initialize()
{
    shader = resource::AssetManager::GetInstance()->Load<resource::ShaderProgram>(
        resource::AssetPath{"game://shaders/arena.shaderprogram"}
    );
    skinnedShader = resource::AssetManager::GetInstance()->Load<resource::ShaderProgram>(
        resource::AssetPath{"game://shaders/character.shaderprogram"}
    );
    modelShader = resource::AssetManager::GetInstance()->Load<resource::ShaderProgram>(
        resource::AssetPath{"game://shaders/model.shaderprogram"}
    );

    std::vector<Float> vertices;
    std::vector<UInt32> indices;
    shapes.assign(static_cast<size_t>(MeshShape::COUNT), nullptr);
    const auto build = [&](const MeshShape shape, const auto &append)
    {
        vertices.clear();
        indices.clear();
        append();
        shapes[static_cast<size_t>(shape)] = CreateMesh(vertices, indices);
    };
    build(MeshShape::CUBE, [&] { AppendUnitCube(vertices, indices); });
    build(MeshShape::SPHERE, [&] { AppendSphere(vertices, indices, 0.0f, 12, 18); });
    build(MeshShape::CHUNK, [&] { AppendSphere(vertices, indices, 0.35f, 5, 7); });
    build(MeshShape::SPLAT_A, [&] { AppendSplat(vertices, indices, 1.0f); });
    build(MeshShape::SPLAT_B, [&] { AppendSplat(vertices, indices, 7.0f); });
    build(MeshShape::SPLAT_C, [&] { AppendSplat(vertices, indices, 13.0f); });
    build(MeshShape::DISC, [&] { AppendDisc(vertices, indices, {0, 0, 0}, 0.5f, 0.0f, 0.0f); });

    vertices.clear();
    indices.clear();
    const FVec3 corners[8] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
                              {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1}};
    const int faces[6][4] = {{0, 1, 2, 3}, {5, 4, 7, 6}, {4, 0, 3, 7},
                             {1, 5, 6, 2}, {3, 2, 6, 7}, {4, 5, 1, 0}};
    for (const auto &face : faces)
    {
        FVec3 quad[4];
        for (int i = 0; i < 4; ++i)
        {
            quad[i] = corners[face[i]];
        }
        AppendQuad(vertices, indices, quad, {0, 1, 0}, {1, 1, 1});
    }
    skyMesh = CreateMesh(vertices, indices);

    // The level meshes start empty and are filled by SetArena.
    vertices.clear();
    indices.clear();
    Push(vertices, Vertex{});
    Push(vertices, Vertex{});
    Push(vertices, Vertex{});
    indices = {0, 1, 2};
    for (resource::Mesh *&mesh : levelMeshes)
    {
        mesh = CreateMesh(vertices, indices);
    }
    kit.Load(std::string(EVO_RESOURCE_DIR) + "/kit/pieces.bin");
    for (int s = 0; s < KIT_SLOT_COUNT; ++s)
    {
        const std::string name = KitSlotName(static_cast<KitSlot>(s));
        const Bool glows = name == "trim1" || name == "padded";
        surfaceTextures[static_cast<size_t>(s)] = resource::AssetManager::GetInstance()->Load<resource::Texture>(
            resource::AssetPath{("game://kit/" + name + ".jpg").c_str()},
            resource::LoadOptions<resource::Texture>{graphics::FilterMode::Trilinear, graphics::WrapMode::Repeat}
        );
        glowTextures[static_cast<size_t>(s)] = resource::AssetManager::GetInstance()->Load<resource::Texture>(
            resource::AssetPath{("game://kit/" + (glows ? name : std::string("none")) + "_glow.jpg").c_str()},
            resource::LoadOptions<resource::Texture>{graphics::FilterMode::Trilinear, graphics::WrapMode::Repeat}
        );
    }

    for (resource::Mesh *mesh : shapes)
    {
        if (mesh == nullptr)
        {
            LOGERROR("Failed to create shape meshes");
            return false;
        }
    }
    if (std::find(levelMeshes.begin(), levelMeshes.end(), nullptr) != levelMeshes.end() || skyMesh == nullptr)
    {
        LOGERROR("Failed to create arena meshes");
        return false;
    }
    lightData.assign(LIGHT_SLOTS / 2, Mat4{});
    return true;
}

void SceneRenderer::SetArena(const Arena &new_arena)
{
    arena = &new_arena;
    theme = new_arena.theme;
    if (bakedArena == static_cast<int>(new_arena.id) || levelMeshes[0] == nullptr)
    {
        return;
    }
    bakedArena = static_cast<int>(new_arena.id);
    // The sky is named after the arena: sky/<name>.jpg.
    std::string file = new_arena.name;
    std::transform(file.begin(), file.end(), file.begin(),
                   [](const Char c) { return static_cast<Char>(std::tolower(static_cast<unsigned char>(c))); });
    skyTexture = resource::AssetManager::GetInstance()->Load<resource::Texture>(
        resource::AssetPath{("game://sky/" + file + ".jpg").c_str()},
        resource::LoadOptions<resource::Texture>{graphics::FilterMode::Linear, graphics::WrapMode::Clamp}
    );
    const auto start = std::chrono::steady_clock::now();
    DressedLevel dressed;
    DressArena(new_arena, kit, dressed);
    std::unordered_map<UInt64, Vertex> cache;
    UInt32 total = 0;
    std::vector<Float> vertices;
    for (int s = 0; s < KIT_SLOT_COUNT; ++s)
    {
        auto &slot_vertices = dressed.vertices[static_cast<size_t>(s)];
        auto &slot_indices = dressed.indices[static_cast<size_t>(s)];
        levelUsed[static_cast<size_t>(s)] = !slot_indices.empty();
        if (slot_indices.empty())
        {
            continue;
        }
        Subdivide(slot_vertices, slot_indices);
        BakeDressed(new_arena, slot_vertices, vertices, cache);
        total += VertexCount(vertices);
        graphics::Renderer::GetInstance()->UpdateMesh(
            levelMeshes[static_cast<size_t>(s)], reinterpret_cast<const Byte *>(vertices.data()),
            static_cast<UInt32>(vertices.size() * sizeof(Float)),
            reinterpret_cast<const Byte *>(slot_indices.data()), static_cast<UInt32>(slot_indices.size())
        );
    }
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    LOGINFO("Built %s: %u vertices (%u lit) in %d ms", new_arena.name.c_str(), total,
            static_cast<UInt32>(cache.size()), static_cast<int>(milliseconds));
}

Float SceneRenderer::SunVisibility(const FVec3 &point) const
{
    if (arena == nullptr)
    {
        return 1.0f;
    }
    return Occluded(*arena, point, math::GetNormalized(theme.sunDirection), 120.0f) ? 0.0f : 1.0f;
}

void SceneRenderer::BeginFrame(const Float frame_time)
{
    for (size_t &used : poolUsed)
    {
        used = 0;
    }
    lights.clear();
    time = frame_time;
    Mat4 theme_a;
    Mat4 theme_b;
    theme_a[0] = FVec4(theme.skyZenith, 0.0f);
    theme_a[1] = FVec4(theme.skyHorizon, 0.0f);
    theme_a[2] = FVec4(theme.skyAmbient, 0.0f);
    theme_a[3] = FVec4(theme.groundAmbient, theme.embers);
    theme_b[0] = FVec4(math::GetNormalized(theme.sunDirection), time);
    theme_b[1] = FVec4(theme.sunColor, theme.fogDensity);
    theme_b[2] = FVec4(theme.fogColor, 0.0f);
    theme_b[3] = FVec4(0.0f, 0.0f, 0.0f, 0.0f);
    themeData = {theme_a, theme_b};
}

void SceneRenderer::AddLight(const DynamicLight &light)
{
    lights.push_back(light);
}

resource::Material *SceneRenderer::CreateMaterial(const Pool pool)
{
    const auto &program = pool == Pool::SKINNED ? skinnedShader : pool == Pool::MODEL ? modelShader : shader;
    auto material = std::make_unique<resource::Material>(program);
    MaterialState state;
    state.isDoubleSided = true;
    state.castsShadows = false;
    state.receivesShadows = false;
    if (pool == Pool::GLOW)
    {
        state.alphaMode = graphics::AlphaMode::Blend;
    }
    material->SetMaterialState(state);
    auto &materials = pools[static_cast<size_t>(pool)];
    materials.push_back(std::move(material));
    return materials.back().get();
}

resource::Material *SceneRenderer::NextMaterial(
    const FVec3 &color, const Float emissive, const Float gloss, const Float mode, const Float sun,
    const Float alpha, Pool pool
)
{
    if (mode == MODE_GLOW || mode == MODE_SHADE)
    {
        pool = Pool::GLOW;
    }
    auto &materials = pools[static_cast<size_t>(pool)];
    size_t &used = poolUsed[static_cast<size_t>(pool)];

    // Pack the theme and this frame's lights once per frame (the first material of the frame).
    if (std::all_of(std::begin(poolUsed), std::end(poolUsed), [](const size_t n) { return n == 0; }))
    {
        // Choose lights: the brightest dynamic ones near the camera, then the nearest level lights.
        std::vector<DynamicLight> chosen = lights;
        const auto weight = [&](const DynamicLight &light)
        {
            const Float distance = math::GetLength(light.position - cameraPosition);
            return (light.color.x + light.color.y + light.color.z) * light.radius / (distance + 4.0f);
        };
        std::sort(chosen.begin(), chosen.end(),
                  [&](const DynamicLight &a, const DynamicLight &b) { return weight(a) > weight(b); });
        if (chosen.size() > static_cast<size_t>(MAX_DYNAMIC_LIGHTS))
        {
            chosen.resize(MAX_DYNAMIC_LIGHTS);
        }
        const size_t dynamic_count = chosen.size();
        if (arena != nullptr)
        {
            std::vector<ArenaLight> statics = arena->lights;
            std::sort(statics.begin(), statics.end(),
                      [&](const ArenaLight &a, const ArenaLight &b)
                      {
                          return math::GetLength(a.position - cameraPosition) - a.radius <
                                 math::GetLength(b.position - cameraPosition) - b.radius;
                      });
            for (size_t i = 0; i < statics.size() && i < static_cast<size_t>(MAX_STATIC_LIGHTS); ++i)
            {
                chosen.push_back(DynamicLight{statics[i].position, statics[i].color, statics[i].radius});
            }
        }
        for (Mat4 &m : lightData)
        {
            m = Mat4{};
            for (int c = 0; c < 4; ++c)
            {
                m[c] = FVec4(0.0f, 0.0f, 0.0f, 0.0f);
            }
        }
        for (size_t i = 0; i < chosen.size() && i < static_cast<size_t>(LIGHT_SLOTS); ++i)
        {
            Mat4 &m = lightData[i / 2];
            const int column = static_cast<int>(i % 2) * 2;
            const Float is_static = i >= dynamic_count ? 1.0f : 0.0f;
            m[column] = FVec4(chosen[i].position, chosen[i].radius);
            m[column + 1] = FVec4(chosen[i].color, is_static);
        }
    }

    if (used == materials.size())
    {
        CreateMaterial(pool);
    }
    resource::Material *material = materials[used++].get();
    material->Set("uTheme", themeData);
    material->Set("uLights", lightData);
    material->Set("uTint", FVec4(color, emissive));
    material->Set("uMaterial", FVec4(gloss, mode, sun, alpha));
    return material;
}

void SceneRenderer::SetCamera(
    const FVec3 &eye, const Float yaw, const Float pitch, const Float fov_degrees, const Float aspect,
    const FVec3 &up
)
{
    cameraPosition = eye;
    auto &camera = graphics::Renderer::GetInstance()->GetCamera();
    const FVec3 forward = math::GetDirectionFromYawPitch(yaw, pitch);
    camera.view = math::GetLookAtMatrix(eye, eye + forward, up);
    camera.projection = math::GetPerspectiveProjectionMatrix(fov_degrees, aspect, NEAR_PLANE, FAR_PLANE);
    // The engine starts from identity and leaves m[3][3] = 1, which makes clip w = z + 1.
    camera.projection[3][3] = 0.0f;
    camera.position = FVec4(eye, 0.0f);
    camera.previousPosition = FVec4(eye, 0.0f);
    viewProjection = camera.projection * camera.view;
}

void SceneRenderer::DrawLevel()
{
    for (int s = 0; s < KIT_SLOT_COUNT; ++s)
    {
        if (!levelUsed[static_cast<size_t>(s)])
        {
            continue;
        }
        resource::Material *material = NextMaterial({1, 1, 1}, 0.0f, 0.3f, MODE_LEVEL, 1.0f, 1.0f);
        if (surfaceTextures[static_cast<size_t>(s)].isValid() && glowTextures[static_cast<size_t>(s)].isValid())
        {
            material->Set("uSurfaceTexture", surfaceTextures[static_cast<size_t>(s)]);
            material->Set("uSurfaceGlow", glowTextures[static_cast<size_t>(s)]);
        }
        graphics::Renderer::GetInstance()->SubmitOpaqueMesh(
            levelMeshes[static_cast<size_t>(s)], material, MakeTransform({0, 0, 0}, {1, 1, 1}, Quat::GetIdentity())
        );
    }
}

void SceneRenderer::DrawSky()
{
    resource::Material *material = NextMaterial({1, 1, 1}, 0.0f, 0.0f, MODE_SKY, 1.0f, 1.0f);
    if (skyTexture.isValid())
    {
        material->Set("uSkyTexture", skyTexture);
    }
    graphics::Renderer::GetInstance()->SubmitOpaqueMesh(
        skyMesh, material, MakeTransform(cameraPosition, {SKY_SCALE, SKY_SCALE, SKY_SCALE}, Quat::GetIdentity())
    );
}

void SceneRenderer::DrawShape(
    const MeshShape shape, const FVec3 &center, const FVec3 &size, const FVec3 &color,
    const Float emissive, const Float yaw, const Float pitch, const Float roll, const SurfaceStyle &style
)
{
    Quat rotation = math::GetQuatFromYawPitch(yaw, pitch);
    if (roll != 0.0f)
    {
        rotation = rotation * math::GetAngleAxis(roll, FVec3{0.0f, 0.0f, 1.0f});
    }
    DrawRotated(shape, center, size, rotation, color, emissive, style);
}

void SceneRenderer::DrawRotated(
    const MeshShape shape, const FVec3 &center, const FVec3 &size, const Quat &rotation,
    const FVec3 &color, const Float emissive, const SurfaceStyle &style
)
{
    graphics::Renderer::GetInstance()->SubmitOpaqueMesh(
        shapes[static_cast<size_t>(shape)],
        NextMaterial(color, emissive, style.gloss, MODE_OBJECT, style.sun, 1.0f),
        MakeTransform(center, size, rotation)
    );
}

void SceneRenderer::DrawLimb(
    const MeshShape shape, const FVec3 &from, const FVec3 &to, const FVec2 &thickness, const Float twist,
    const FVec3 &color, const Float emissive, const SurfaceStyle &style
)
{
    const FVec3 delta = to - from;
    const Float length = math::GetLength(delta);
    if (length < 0.0001f)
    {
        return;
    }
    const FVec3 direction = delta * (1.0f / length);
    // Shortest rotation that turns +y onto the limb, after twisting about +y.
    const FVec3 axis{direction.z, 0.0f, -direction.x};
    const Float axis_length = math::GetLength(axis);
    Quat align = Quat::GetIdentity();
    if (axis_length > 0.0001f)
    {
        align = math::GetAngleAxis(std::acos(math::Clamp(direction.y, -1.0f, 1.0f)), axis * (1.0f / axis_length));
    }
    else if (direction.y < 0.0f)
    {
        align = math::GetAngleAxis(math::PI, FVec3{1.0f, 0.0f, 0.0f});
    }
    const Quat rotation = align * math::GetAngleAxis(twist, FVec3{0.0f, 1.0f, 0.0f});
    DrawRotated(shape, (from + to) * 0.5f, {thickness.x, length, thickness.y}, rotation, color, emissive, style);
}

void SceneRenderer::DrawDecal(
    const MeshShape shape, const FVec3 &position, const FVec3 &normal, const Float size, const Float spin,
    const FVec3 &color, const Float gloss
)
{
    const Quat rotation = AlignUpTo(normal) * math::GetAngleAxis(spin, FVec3{0.0f, 1.0f, 0.0f});
    const Bool shade = shape == MeshShape::DISC;
    resource::Material *material =
        shade ? NextMaterial(color, 0.0f, 0.0f, MODE_SHADE, 1.0f, gloss)
              : NextMaterial(color, 0.0f, gloss, MODE_OBJECT, 1.0f, 1.0f);
    const graphics::Transform transform =
        MakeTransform(position + normal * 0.015f, {size, size, size}, rotation);
    if (shade)
    {
        graphics::Renderer::GetInstance()->SubmitTransparentMesh(shapes[static_cast<size_t>(shape)], material, transform);
    }
    else
    {
        graphics::Renderer::GetInstance()->SubmitOpaqueMesh(shapes[static_cast<size_t>(shape)], material, transform);
    }
}

void SceneRenderer::DrawGlow(const FVec3 &center, const Float radius, const FVec3 &color, const Float alpha)
{
    graphics::Renderer::GetInstance()->SubmitTransparentMesh(
        shapes[static_cast<size_t>(MeshShape::SPHERE)],
        NextMaterial(color, 1.0f, 0.0f, MODE_GLOW, 1.0f, alpha),
        MakeTransform(center, {radius, radius, radius}, Quat::GetIdentity())
    );
}

void SceneRenderer::DrawBeam(
    const FVec3 &start, const FVec3 &end, const Float width, const FVec3 &color, const Float emissive
)
{
    const FVec3 delta = end - start;
    const Float length = math::GetLength(delta);
    if (length < 0.01f)
    {
        return;
    }
    Float yaw = 0.0f;
    Float pitch = 0.0f;
    math::GetYawPitchFromDirection(delta, yaw, pitch);
    DrawShape(
        MeshShape::CUBE, math::GetLerp(start, end, 0.5f), {width, width, length}, color, emissive,
        yaw, pitch
    );
}

void SceneRenderer::DrawSkinned(
    resource::Mesh *mesh, const resource::AssetProxy<resource::Texture> &texture, const std::vector<Mat4> &bones,
    const FVec3 &position, const FVec3 &tint, const Float emissive, const SurfaceStyle &style
)
{
    if (mesh == nullptr || !texture.isValid() || bones.empty() || !skinnedShader.isValid())
    {
        return;
    }
    resource::Material *material =
        NextMaterial(tint, emissive, style.gloss, MODE_OBJECT, style.sun, 1.0f, Pool::SKINNED);
    material->Set("uAlbedo", texture);
    material->Set("uFinalBonesMatrices", bones);
    graphics::Renderer::GetInstance()->SubmitOpaqueMesh(
        mesh, material, MakeTransform(position, {1.0f, 1.0f, 1.0f}, Quat::GetIdentity())
    );
}

void SceneRenderer::DrawModel(
    resource::Mesh *mesh, const resource::AssetProxy<resource::Texture> &texture, const FVec3 &position,
    const Quat &rotation, const FVec3 &scale, const FVec3 &pivot, const FVec3 &tint, const Float emissive,
    const SurfaceStyle &style
)
{
    if (mesh == nullptr || !texture.isValid() || !modelShader.isValid())
    {
        return;
    }
    resource::Material *material = NextMaterial(tint, emissive, style.gloss, MODE_OBJECT, style.sun, 1.0f, Pool::MODEL);
    material->Set("uAlbedo", texture);
    const FVec3 scaled_pivot{pivot.x * scale.x, pivot.y * scale.y, pivot.z * scale.z};
    graphics::Renderer::GetInstance()->SubmitOpaqueMesh(
        mesh, material, MakeTransform(position - rotation * scaled_pivot, scale, rotation)
    );
}

Bool SceneRenderer::Project(
    const FVec3 &world, FVec2 &screen, const Float screen_width, const Float screen_height
) const
{
    const FVec4 clip = viewProjection * FVec4(world, 1.0f);
    if (clip.w <= 0.05f)
    {
        return false;
    }
    const Float x = clip.x / clip.w;
    const Float y = clip.y / clip.w;
    screen.x = (x * 0.5f + 0.5f) * screen_width;
    screen.y = (1.0f - (y * 0.5f + 0.5f)) * screen_height;
    return x > -1.2f && x < 1.2f && y > -1.2f && y < 1.2f;
}
} // namespace evo
