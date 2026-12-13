#include "render/static_model.h"

#include "ecs/components/mesh.h"
#include "ecs/components/name.h"
#include "ecs/components/opaque_material.h"
#include "ecs/core/scene.h"
#include "ecs/core/scene_view.h"
#include "resource/asset_manager.h"
#include "resource/material.h"
#include "resource/mesh.h"
#include "resource/texture.h"
#include "utils/logger.h"

#include "compiled/warning_off.h"
#include <algorithm>
#include "compiled/warning_on.h"

namespace evo
{
Bool StaticModel::Load(const std::string &path)
{
    parts.clear();
    scene = resource::AssetManager::GetInstance()->Load<ecs::Scene>(resource::AssetPath{path.c_str()});
    if (!scene.isValid() || scene.get() == nullptr)
    {
        LOGERROR("Could not load model %s", path.c_str());
        return false;
    }
    ecs::Scene &model = *scene.get();
    for (const ecs::EntityID entity : ecs::SceneView<ecs::components::Mesh>(model))
    {
        const auto *component = model.Get<ecs::components::Mesh>(entity);
        const auto *material = model.Get<ecs::components::OpaqueMaterial>(entity);
        if (!component->mesh.isValid() || material == nullptr || !material->material.isValid())
        {
            continue;
        }
        Part part;
        part.mesh = component->mesh.get();
        const auto &textures = material->material->GetMaterialData().textureParameters;
        if (const auto it = textures.find("baseColorTexture"); it != textures.end())
        {
            part.texture = it->second;
        }
        if (const auto *name = model.Get<ecs::components::Name>(entity))
        {
            part.name = name->name;
        }
        if (part.mesh != nullptr && part.texture.isValid())
        {
            parts.push_back(std::move(part));
        }
    }
    if (parts.empty())
    {
        LOGERROR("%s has no textured mesh", path.c_str());
        return false;
    }
    bounds = parts.front().mesh->localBounds;
    for (const Part &part : parts)
    {
        const auto &b = part.mesh->localBounds;
        bounds.min = FVec3{std::min(bounds.min.x, b.min.x), std::min(bounds.min.y, b.min.y),
                           std::min(bounds.min.z, b.min.z)};
        bounds.max = FVec3{std::max(bounds.max.x, b.max.x), std::max(bounds.max.y, b.max.y),
                           std::max(bounds.max.z, b.max.z)};
    }
    return true;
}
} // namespace evo
