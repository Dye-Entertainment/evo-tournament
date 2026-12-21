#include "game/evo_tournament.h"
#include "core/scene_manager.h"
#include "game/game_scene.h"
#include "graphics/renderer.h"

namespace
{
// Smooths the blocky arenas' edges. The browser gets FXAA, a single cheap pass that suits phones;
// natively 4x MSAA (clamped to what the GPU supports). The engine's -msaa / -fxaa command line
// options win when given.
void SetDefaultAntiAliasing()
{
    auto *renderer = graphics::Renderer::GetInstance();
    const graphics::AntiAliasingSettings &current = renderer->GetAntiAliasing();
    if (current.msaaSamples > 1 || current.fxaa)
    {
        return;
    }
#ifdef __EMSCRIPTEN__
    renderer->SetAntiAliasing(graphics::AntiAliasingSettings{1, true});
#else
    renderer->SetAntiAliasing(graphics::AntiAliasingSettings{4, false});
#endif
}
} // namespace

Bool EvoTournament::DerrivedInitialize()
{
    SetDefaultAntiAliasing();
    // SceneManager does not take ownership; the scene lives for the whole process.
    auto *scene = new evo::GameScene();
    core::SceneManager::GetInstance()->AddScene("Arena", scene);
    return true;
}

Bool EvoTournament::UpdateLoop(const Double elapsed_seconds)
{
    static_cast<void>(elapsed_seconds);
    return true;
}
