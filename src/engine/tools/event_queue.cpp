#include "event_queue.h"

#include <stdexcept>

#include "engine/game/event.h"

namespace engine::tools
{
  auto EventQueue::push( game::Event event ) -> void
  {
    m_pendingEvents.push( event );
  }

  auto EventQueue::pop( game::Event& event ) -> bool
  {
    if ( m_currentEvents.empty() )
      return false;

    event = m_currentEvents.front();
    m_currentEvents.pop();

    return true;
  }

  auto EventQueue::swapQueues() -> void
  {
    if ( !m_currentEvents.empty() )
      throw std::logic_error( "Current event queue must be empty before swapping" );

    m_currentEvents.swap( m_pendingEvents );
  }
}  // namespace engine::tools
