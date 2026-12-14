#pragma once

namespace engine
{
class Engine;
class EventQueue;
}

namespace engine::Platform
{
auto run( Engine& engine, EventQueue& eventQueue ) -> void;
auto terminate() -> void;
}  // namespace engine::Platform
