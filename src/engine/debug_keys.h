#pragma once

#include <optional>

#include "engine/game/event.h"
#include "engine/renderer/collision_debug.h"
#include "engine/renderer/performance_metrics.h"

namespace engine
{
  // Only explicitly bound keys are reserved for debugging.
  struct DebugKeys
  {
    std::optional< game::Key > m_metrics{};
    std::optional< game::Key > m_maximum{};
    std::optional< game::Key > m_current{};
    std::optional< game::Key > m_natural{};
    std::optional< game::Key > m_mesh{};
  };

  // Consume both edges so the game never receives an unmatched release.
  [[nodiscard]] inline auto consumeDebugKey(
      const DebugKeys& keys, const game::Event& event,
      renderer::PerformanceMetrics& metrics, renderer::CollisionDebug& layers )
      -> bool
  {
    if ( event.m_type != game::EventType::Keyboard &&
         event.m_type != game::EventType::MouseButton )
      return false;

    const auto toggle = [ &event ]( std::optional< game::Key > key,
                                    bool& visible ) -> bool
    {
      if ( key != event.m_key )
        return false;
      if ( event.m_action == game::KeyAction::Pressed )
        visible = !visible;
      return true;
    };
    return toggle( keys.m_metrics, metrics.m_visible ) ||
           toggle( keys.m_maximum, layers.m_maximum ) ||
           toggle( keys.m_current, layers.m_current ) ||
           toggle( keys.m_natural, layers.m_natural ) ||
           toggle( keys.m_mesh, layers.m_mesh );
  }
}  // namespace engine
