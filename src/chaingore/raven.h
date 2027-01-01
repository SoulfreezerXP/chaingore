#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model_entity.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace chaingore
{
  class Raven final : public engine::game::ModelEntity
  {
  public:
    Raven( const std::shared_ptr< const engine::game::Model >& model,
           glm::vec3 perch, float heading, EntityId player,
           Feedback& feedback );

  protected:
    auto update( double dt, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;
    auto onTrigger( const std::vector< engine::game::TriggerMessage >& messages,
                    engine::game::TriggerState newState ) -> void override;

  private:
    const EntityId m_player;
    const std::uint32_t m_fly;
    Feedback& m_feedback;
    bool m_alarmed{};
    float m_flightTime{};
  };
}  // namespace chaingore
