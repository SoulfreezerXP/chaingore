#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game/engine_tools_interface.h"

namespace engine::game
{
  class AssetManagerInterface;
}

namespace engine::tools
{
  // Borrows only the engine state exposed to game callbacks.
  class EngineTools final : public game::EngineToolsInterface
  {
  public:
    EngineTools( game::AssetManagerInterface& assetManager,
                 bool& terminationRequested );

    [[nodiscard]] auto assets() -> game::AssetManagerInterface& override;
    [[nodiscard]] auto viewportDimensions() const -> glm::vec2 override;
    auto requestExit() -> void override;

  private:
    game::AssetManagerInterface& m_assets;
    bool& m_terminationRequested;
  };
}  // namespace engine::tools
