#pragma once

#include <map>
#include <queue>

#include "engine/game/event.h"
#include "engine/renderer/collision_debug.h"

namespace engine::tools
{
  class EventQueue;

  using InputQueue = std::queue< game::Event >;

  class InputProcessor
  {
  public:
    auto process( InputQueue& inputQueue, EventQueue& eventQueue,
                  double tickStartMs ) -> void;

    [[nodiscard]] auto metricsVisible() const -> bool
    {
      return m_metricsVisible;
    }

    [[nodiscard]] auto collisionDebug() const -> renderer::CollisionDebug
    {
      return m_collisionDebug;
    }

  private:
    renderer::CollisionDebug m_collisionDebug;
    bool m_metricsVisible{ true };
    std::map< game::Key, game::KeyAction > m_physicalKeyStates;
    std::map< game::Key, game::KeyAction > m_effectiveKeyStates;
  };
}  // namespace engine::tools
