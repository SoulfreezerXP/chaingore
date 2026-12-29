#pragma once

namespace engine::renderer
{
  // Rates and average wall-clock processing times over the last sample.
  struct PerformanceMetrics
  {
    double m_fps{};
    double m_tps{};
    double m_tickMs{};
    double m_renderMs{};
    bool m_visible{ true };
  };
}  // namespace engine::renderer
