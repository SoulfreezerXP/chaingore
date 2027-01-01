#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "combat.h"
#include "enemy.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace chaingore
{
  class Shambler final : public Enemy
  {
  public:
    Shambler( const std::shared_ptr< const engine::game::Model >& model,
              Encounter encounter, Patrol patrol );

  protected:
    auto chooseBlow() -> Blow override;
    auto strike( engine::game::UpdateState& newState, TriggerContexts& contexts,
                 std::optional< Attack > attack, bool groundImpact )
        -> void override;

  private:
    Strike m_strike;
    const engine::game::CollisionShapeId m_hand;
    const std::uint32_t m_swipe;
  };
}  // namespace chaingore
