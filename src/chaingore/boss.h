#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "enemy.h"
#include "engine/game/entity_state.h"
#include "trigger_context.h"

namespace chaingore
{
  class WeaponEntity;
  class Boss final : public Enemy
  {
  public:
    auto equip( engine::game::Level& level, WeaponEntity& weapon ) -> void;
    auto dropWeapon( engine::game::Level& level ) -> WeaponEntity&;
    Boss( const std::shared_ptr< const engine::game::Model >& model,
          Encounter encounter, Patrol patrol );

  protected:
    auto chooseBlow() -> Blow override;
    auto approach( engine::game::UpdateState& newState, float distance )
        -> float override;
    auto strike( engine::game::UpdateState& newState, TriggerContexts& contexts,
                 std::optional< Attack > attack, bool groundImpact )
        -> void override;

  private:
    WeaponEntity* m_weapon{};
    const std::uint32_t m_grip, m_chop, m_sweep, m_rush;
    bool m_overhead{};
  };
}  // namespace chaingore
