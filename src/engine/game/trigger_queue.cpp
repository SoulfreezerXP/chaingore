#include "trigger_queue.h"

#include <algorithm>
#include <utility>

#include "engine/game/entity.h"
#include "engine/game/trigger.h"

namespace engine::game
{
  auto TriggerQueue::push( Entity& source, Entity& target, TriggerType type ) -> void
  {
    auto& batch =
        m_pendingTriggers
            .try_emplace( target.id(), TriggerBatch{ .m_target = &target,
                                                     .m_triggers = {} } )
            .first->second;

    // Multiple shape pairs or reciprocal movement can report the same contact.
    // Independent signals are not deduplicated.
    if ( type == TriggerType::Contact &&
         std::ranges::any_of( batch.m_triggers, [&]( const Trigger& trigger ) -> bool
         {
           return trigger.m_type == TriggerType::Contact && trigger.m_source == &source;
         } ) )
      return;

    batch.m_triggers.push_back( Trigger{ .m_source = &source, .m_type = type } );
  }

  auto TriggerQueue::dispatch() -> void
  {
    // Notifications queued during callbacks belong to the next tick.
    const auto current = std::exchange( m_pendingTriggers, {} );
    for ( const auto& entry : current )
      entry.second.m_target->onTrigger( entry.second.m_triggers );
  }
}  // namespace engine::game
