#pragma once

#include <map>
#include <vector>

#include "engine/game/entity.h"
#include "engine/game/trigger.h"

namespace engine::game
{
  // Level-local notifications grouped by recipient.
  class TriggerQueue
  {
  public:
    auto push( Entity& source, Entity& target, TriggerType type ) -> void;

    // Deliver one batch per recipient; new triggers remain pending for next tick.
    auto dispatch() -> void;

  private:
    struct TriggerBatch
    {
      Entity* m_target;
      std::vector< Trigger > m_triggers;
    };

    std::map< EntityId, TriggerBatch > m_pendingTriggers;
  };
}  // namespace engine::game
