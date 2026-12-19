#include "engine/event_queue.h"

#include <cassert>

namespace engine
{
  auto EventQueue::push( Event event ) -> void
  {
    m_pending.push( event );
  }

  auto EventQueue::pop( Event& event ) -> bool
  {
    if ( m_current.empty() )
    {
      return false;
    }
    event = m_current.front();
    m_current.pop();
    return true;
  }

  auto EventQueue::swapQueues() -> void
  {
    assert( m_current.empty() );
    m_current.swap( m_pending );
  }
}  // namespace engine
