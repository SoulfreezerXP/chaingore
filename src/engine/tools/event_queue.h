#pragma once

#include <queue>

#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"

namespace engine::tools
{
  class EventQueue : public game::EventReaderInterface
  {
  public:
    auto push( game::Event event ) -> void;
    auto pop( game::Event& event ) -> bool override;
    // The current queue must be fully consumed before swapping.
    auto swapQueues() -> void;

  private:
    std::queue< game::Event > m_currentEvents;
    std::queue< game::Event > m_pendingEvents;
  };
}  // namespace engine::tools
