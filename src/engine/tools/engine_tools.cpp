#include "engine_tools.h"

#include <glm/ext/vector_float2.hpp>

#include "../platform/platform.h"
#include "engine/game/asset_manager_interface.h"

namespace engine::tools
{
  EngineTools::EngineTools( game::AssetManagerInterface& assetManager,
                            bool& terminationRequested )
      : m_assets{ assetManager }, m_terminationRequested{ terminationRequested }
  {
  }

  auto EngineTools::assets() -> game::AssetManagerInterface&
  {
    return m_assets;
  }

  auto EngineTools::viewportDimensions() const -> glm::vec2
  {
    return platform::Platform::viewportDimensions();
  }

  auto EngineTools::requestExit() -> void
  {
    m_terminationRequested = true;
  }
}  // namespace engine::tools
