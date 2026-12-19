#pragma once

#include "engine/InputProcessor.h"

namespace engine
{
class Engine;
}

namespace engine::Platform
{
auto run( Engine& engine, InputQueue& inputQueue ) -> void;
auto terminate() -> void;
}  // namespace engine::Platform
