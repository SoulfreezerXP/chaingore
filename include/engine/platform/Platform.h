#pragma once

#include "engine/InputProcessor.h"

namespace engine
{
class Engine;
}  // namespace engine

namespace engine::Platform
{
auto initialize() -> bool;
auto run( Engine& engine, InputQueue& inputQueue ) -> void;
auto terminate() -> void;
}  // namespace engine::Platform
