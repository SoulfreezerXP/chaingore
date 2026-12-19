#pragma once

#include <map>
#include <queue>

#include "engine/event_queue.h"

namespace engine
{
  using InputQueue = std::queue< Event >;

  class InputProcessor
  {
  public:
    auto process( InputQueue& input, EventQueue& events ) -> void;

  private:
    std::map< Key, KeyAction > m_realKeyStates;
    std::map< Key, KeyAction > m_virtualKeyStates;
  };
}  // namespace engine
