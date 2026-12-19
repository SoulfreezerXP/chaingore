#pragma once

#include "engine/input_processor.h"

namespace engine
{
  class Engine;

  class Platform
  {
  public:
    static auto run( Engine& engine, InputQueue& inputQueue ) -> void;
    static auto terminate() -> void;

  private:
    static auto onFrame( double time, void* data ) -> bool;
  };
}  // namespace engine
