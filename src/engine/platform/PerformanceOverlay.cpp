#include "PerformanceOverlay.h"

#include <emscripten/emscripten.h>

#include "engine/Engine.h"

extern "C" auto recordPerformanceFrame( double time, double duration,
                                        bool running ) -> void;

namespace engine::Platform
{
auto runFrameWithPerformanceOverlay( Engine& engine, double time ) -> bool
{
  const auto start = emscripten_get_now();
  const auto running = engine.loop( time );
  recordPerformanceFrame( time, emscripten_get_now() - start, running );
  return running;
}
}  // namespace engine::Platform
