#pragma once

namespace engine
{
class EventQueue;
}

namespace engine::Platform
{
using FrameCallback = bool ( * )( double, void* );

auto run( FrameCallback callback, void* data, EventQueue& eventQueue ) -> void;
auto terminate() -> void;
}  // namespace engine::Platform
