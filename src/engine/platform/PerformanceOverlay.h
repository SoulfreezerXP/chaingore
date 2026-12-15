#pragma once

namespace engine
{
class Engine;
}  // namespace engine

namespace engine::Platform
{
auto runFrameWithPerformanceOverlay( Engine& engine, double time ) -> bool;
}  // namespace engine::Platform
