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

  private:
    std::map< game::Key, game::KeyAction > m_realKeyStates;
    std::map< game::Key, game::KeyAction > m_virtualKeyStates;
  };
}  // namespace engine::tools
