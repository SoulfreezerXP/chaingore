#pragma once

#include <cstdint>
#include <memory>

#include "enemy.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace chaingore
{
  class Shambler final : public Enemy
  {
  public:
    Shambler( const std::shared_ptr< const engine::game::Model >& model,
              Encounter encounter, Patrol patrol );

  protected:
    auto chooseBlow() -> Blow override;
    auto strikingShape( engine::game_ext::UpdateState& )
        -> engine::game_ext::CollisionShapeId override;

  private:
    const engine::game_ext::CollisionShapeId m_hand;
    const std::uint32_t m_swipe;
  };
}  // namespace chaingore
