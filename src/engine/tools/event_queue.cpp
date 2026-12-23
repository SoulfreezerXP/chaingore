#include "event_queue.h"

#include <stdexcept>

#include "engine/game/event.h"

namespace engine::tools
{
  auto EventQueue::push( game::Event event ) -> void
  {
    m_pending.push( event );
  }

  auto EventQueue::pop( game::Event& event ) -> bool
  {
    if ( m_current.empty() )
      return false;

    event = m_current.front();
    m_current.pop();

    return true;
  }

  auto EventQueue::swapQueues() -> void
  {
    if ( !m_current.empty() )
      throw std::logic_error( "Current event queue must be empty before swapping" );

    m_current.swap( m_pending );
  }
}  // namespace engine::tools
