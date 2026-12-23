#pragma once

#include <glm/ext/vector_float2.hpp>

#include "../tools/input_processor.h"

namespace engine
{
  class Engine;
}

namespace engine::platform
{
  class Platform
  {
  public:
    static auto run( Engine& engine, tools::InputQueue& inputQueue ) -> void;
    static auto terminate() -> void;
    [[nodiscard]] static auto time() -> double;
    [[nodiscard]] static auto viewportDimensions() -> glm::vec2;

  private:
    static auto onFrame( double, void* data ) -> bool;
  };
}  // namespace engine::platform
