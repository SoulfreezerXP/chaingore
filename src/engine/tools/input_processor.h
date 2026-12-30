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
    auto process( game::Event event, EventQueue& eventQueue,
                  double tickStartMs ) -> void;

  private:
    std::map< game::Key, game::KeyAction > m_physicalKeyStates;
    std::map< game::Key, game::KeyAction > m_effectiveKeyStates;
  };
}  // namespace engine::tools
