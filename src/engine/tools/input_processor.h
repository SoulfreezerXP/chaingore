#pragma once

#include <map>
#include <queue>

#include "engine/game/event.h"

namespace engine::tools
{
  class EventQueue;

  using InputQueue = std::queue< game::Event >;

  class InputProcessor
  {
  public:
    auto process( InputQueue& inputQueue, EventQueue& eventQueue ) -> void;

    [[nodiscard]] auto metricsVisible() const -> bool
    {
      return m_metricsVisible;
    }

  private:
    bool m_metricsVisible{ true };
    std::map< game::Key, game::KeyAction > m_physicalKeyStates;
    std::map< game::Key, game::KeyAction > m_effectiveKeyStates;
  };
}  // namespace engine::tools
