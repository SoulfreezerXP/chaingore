#pragma once

#include <glm/ext/vector_float2.hpp>

namespace engine::game
{
  class AssetManager;

  class EngineToolsInterface
  {
  public:
    virtual ~EngineToolsInterface() = default;

    [[nodiscard]] virtual auto assets() -> AssetManager& = 0;
    [[nodiscard]] virtual auto viewportDimensions() const -> glm::vec2 = 0;
    virtual auto requestExit() -> void = 0;
  };
}  // namespace engine::game
