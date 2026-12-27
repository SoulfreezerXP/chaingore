#pragma once

#include <glm/ext/vector_float2.hpp>

namespace engine::game
{
  class AssetManagerInterface;
  class SoundManagerInterface;

  class EngineToolsInterface
  {
  public:
    [[nodiscard]] virtual auto assetManager() -> AssetManagerInterface& = 0;
    [[nodiscard]] virtual auto soundManager() -> SoundManagerInterface& = 0;
    // Logical viewport size, zero when the drawing area is unavailable.
    [[nodiscard]] virtual auto viewportDimensions() const -> glm::vec2 = 0;
    virtual auto requestExit() -> void = 0;

  protected:
    virtual ~EngineToolsInterface() = default;
  };
}  // namespace engine::game
