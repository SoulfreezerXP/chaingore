#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  class Raven final : public engine::game_ext::ModelEntity
  {
  public:
    Raven( const std::shared_ptr< const engine::game::Model >& model,
           glm::vec3 perch, float heading, EntityId player,
           Feedback& feedback );

  protected:
    auto update( double dt, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;
    auto onTrigger(
        const std::vector< engine::game_ext::TriggerMessage >& messages,
        engine::game_ext::TriggerState newState ) -> void override;

  private:
    const EntityId m_player;
    const std::uint32_t m_fly;
    Feedback& m_feedback;
    bool m_alarmed{};
    float m_flightTime{};
  };
}  // namespace chaingore
