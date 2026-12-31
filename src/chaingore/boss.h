#pragma once

#include <cstdint>
#include <memory>

#include "enemy.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace chaingore
{
  class Boss final : public Enemy
  {
  public:
    Boss( const std::shared_ptr< const engine::game::Model >& model,
          std::shared_ptr< const engine::game::Model > cleaver,
          Encounter encounter, Patrol patrol );

  protected:
    auto chooseBlow() -> Blow override;
    auto approach( engine::game_ext::UpdateState& newState, float distance )
        -> float override;
    auto strikingShape( engine::game_ext::UpdateState& newState )
        -> engine::game_ext::CollisionShapeId override;

  private:
    std::shared_ptr< const engine::game::Model > m_cleaver;
    const std::uint32_t m_grip, m_chop, m_sweep, m_rush;
    engine::game_ext::CollisionShapeId m_blade{};
    bool m_overhead{};
  };
}  // namespace chaingore
