#include "PerformanceOverlay.h"

#include <emscripten/emscripten.h>

#include "engine/Engine.h"

extern "C" auto recordPerformanceFrame( double time, double duration, int ticks,
                                        bool running, double discardedMs ) -> void;

namespace engine::Platform
{
auto runFrameWithPerformanceOverlay( Engine& engine, double time ) -> bool
{
  const auto start = emscripten_get_now();
  const auto result = engine.loop( time );
  recordPerformanceFrame( time, emscripten_get_now() - start, result.ticks,
                          result.running, result.discardedMs );
  return result.running;
}
}  // namespace engine::Platform
