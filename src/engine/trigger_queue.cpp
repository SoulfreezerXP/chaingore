#include "engine/trigger_queue.h"

#include <cassert>

#include "engine/entity.h"
#include "engine/trigger_event.h"

namespace engine
{
  auto TriggerQueue::push( const Entity& source, Entity& target,
                           TriggerReason reason ) -> void
  {
    auto& batch = m_pending.try_emplace(
        target.id(), Batch{ .m_target = &target, .m_events = {} } ).first->second;
    batch.m_events.push_back(
        TriggerEvent{ .m_source = &source, .m_reason = reason } );
  }

  auto TriggerQueue::dispatch() -> void
  {
    assert( m_current.empty() );
    m_current.swap( m_pending );

    for ( auto& entry : m_current )
      entry.second.m_target->onTrigger( entry.second.m_events );

    m_current.clear();
  }
}  // namespace engine
