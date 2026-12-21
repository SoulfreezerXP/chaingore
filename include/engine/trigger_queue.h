#pragma once

#include <map>
#include <vector>

#include "engine/entity.h"
#include "engine/trigger_event.h"

namespace engine
{
  // Non-owning, level-local queue. Entities must survive queued delivery.
  class TriggerQueue
  {
  public:
    auto push( const Entity& source, Entity& target, TriggerReason reason )
        -> void;

    // Deliver one batch per recipient. New events remain pending.
    auto dispatch() -> void;

  private:
    struct Batch
    {
      Entity* m_target{};
      std::vector< TriggerEvent > m_events;
    };

    std::map< EntityId, Batch > m_current;
    std::map< EntityId, Batch > m_pending;
  };
}  // namespace engine
