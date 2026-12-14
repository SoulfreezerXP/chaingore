#pragma once

namespace engine
{
class Engine;
class EventQueue;
}

namespace engine::Platform
{
using FrameCallback = bool ( * )( double, void* );

auto run( FrameCallback callback, Engine& engine, EventQueue& eventQueue )
    -> void;
auto terminate() -> void;
}  // namespace engine::Platform
