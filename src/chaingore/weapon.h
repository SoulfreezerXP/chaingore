#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <vector>

#include "combat.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_state.h"
#include "engine/game/trigger_message.h"
#include "pickup.h"
#include "trigger_context.h"

namespace chaingore
{
  // Commands from the carrier are consumed by this weapon's own update
  // before the level tests contacts. The weapon owns its attack window.
  class WeaponEntity final : public engine::game::ModelEntity
  {
  public:
    WeaponEntity( const std::shared_ptr< const engine::game::Model >& model,
                  Weapon kind, TriggerContexts& contexts, Feedback& feedback,
                  glm::vec3 center = {},
                  const Interaction* interaction = nullptr );
    [[nodiscard]] auto kind() const -> Weapon
    {
      return m_kind;
    }
    [[nodiscard]] auto inReach( const engine::game::Level& level ) const
        -> bool;
    auto attach( engine::game::Level& level, EntityId carrier,
                 std::uint32_t bone ) -> void;
    auto drop( engine::game::Level& level ) -> void;
    auto swing( std::optional< Attack > attack, bool running,
                bool guarding = false, bool groundImpact = false ) -> void;

  protected:
    auto update( double seconds, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;
    auto onTrigger( const std::vector< engine::game::TriggerMessage >& messages,
                    engine::game::TriggerState newState ) -> void override;
    auto draw( engine::game::DrawInterface& renderer,
               const engine::game::RenderStates& states ) const
        -> void override;

  private:
    Weapon m_kind;
    TriggerContexts& m_contexts;
    Feedback& m_feedback;
    const Interaction* m_interaction;
    std::vector< engine::game::CollisionShapeId > m_edges;
    Strike m_strike;
    mutable engine::game::TransformState m_beacon;
    std::optional< Attack > m_attack;
    bool m_carried{}, m_falling{}, m_running{}, m_guarding{}, m_groundImpact{},
        m_impacted{};
  };
}  // namespace chaingore
