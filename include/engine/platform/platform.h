#pragma once

#include "engine/input_processor.h"

namespace engine
{
  class Engine;
}

namespace engine::Platform
{
  auto run( Engine& engine, InputQueue& inputQueue ) -> void;
  auto terminate() -> void;
}  // namespace engine::Platform
