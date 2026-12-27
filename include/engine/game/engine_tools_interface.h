#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game/event.h"

namespace engine::game
{
  class AssetManagerInterface;
  class SoundEngineInterface;

  class EngineToolsInterface
  {
  public:
    [[nodiscard]] virtual auto assetManager() -> AssetManagerInterface& = 0;
    [[nodiscard]] virtual auto soundEngine() -> SoundEngineInterface& = 0;
    // Logical viewport size, zero when the drawing area is unavailable.
    [[nodiscard]] virtual auto viewportDimensions() const -> glm::vec2 = 0;
    // These are requests. The platform may keep the window or pointer free.
    virtual auto setMouseMode( MouseMode mode ) -> void = 0;
    virtual auto requestFullscreen() -> void = 0;
    virtual auto requestExit() -> void = 0;

  protected:
    virtual ~EngineToolsInterface() = default;
  };
}  // namespace engine::game
