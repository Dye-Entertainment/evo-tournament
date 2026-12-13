#pragma once
#include "primitive/axis_aligned_box.h"
#include "resource/asset_proxy.h"

#include "compiled/warning_off.h"
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace ecs
{
class Scene;
}
namespace resource
{
class Mesh;
class Texture;
} // namespace resource

namespace evo
{
// A static textured model loaded from a .glb (read by the engine's glTF reader): one or more
// named meshes, each with its own texture (see tools/import_art.py, which makes them).
class StaticModel
{
  public:
    struct Part
    {
        std::string name;
        resource::Mesh *mesh = nullptr;
        resource::AssetProxy<resource::Texture> texture;
    };

    Bool Load(const std::string &path);
    [[nodiscard]]
    Bool IsLoaded() const
    {
        return !parts.empty();
    }
    [[nodiscard]]
    const std::vector<Part> &GetParts() const
    {
        return parts;
    }
    // The bounds of all the parts together, in the model's own units.
    [[nodiscard]]
    const primitive::AxisAlignedBox &GetBounds() const
    {
        return bounds;
    }

  private:
    resource::AssetProxy<ecs::Scene> scene;
    std::vector<Part> parts;
    primitive::AxisAlignedBox bounds;
};
} // namespace evo
