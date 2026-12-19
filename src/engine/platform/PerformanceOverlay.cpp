#include "PerformanceOverlay.h"

#include <emscripten/emscripten.h>

#include "engine/Engine.h"

extern "C" auto recordPerformanceFrame( double time, double duration, int ticks,
                                        bool running, double discardedMs,
                                        double simulationMs, double submissionMs,
                                        double rendererMs, double drawCalls,
                                        double triangles, double shadowDrawCalls,
                                        double shadowTriangles, double meshUploads,
                                        double textureUploads ) -> void;

namespace engine::Platform
{
auto runFrameWithPerformanceOverlay( Engine& engine, double time ) -> bool
{
  const auto start = emscripten_get_now();
  const auto result = engine.loop( time );
  const auto& stats = result.renderStats;
  recordPerformanceFrame( time, emscripten_get_now() - start, result.ticks,
                          result.running, result.discardedMs, result.simulationMs,
                          result.submissionMs, result.rendererMs,
                          static_cast<double>( stats.drawCalls ),
                          static_cast<double>( stats.triangles ),
                          static_cast<double>( stats.shadowDrawCalls ),
                          static_cast<double>( stats.shadowTriangles ),
                          static_cast<double>( stats.meshUploads ),
                          static_cast<double>( stats.textureUploads ) );
  return result.running;
}
}  // namespace engine::Platform
