#pragma once

#include <queue>

#include "engine/game/event.h"
#include "engine/game/event_reader.h"

namespace engine
{
  class EventQueue : public game::EventReader
  {
  public:
    auto push( game::Event event ) -> void;
    auto pop( game::Event& event ) -> bool override;
    // The current queue must be fully consumed before swapping.
    auto swapQueues() -> void;

  private:
    std::queue< game::Event > m_current;
    std::queue< game::Event > m_pending;
  };
}  // namespace engine
