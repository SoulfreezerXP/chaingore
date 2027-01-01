#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  class Bat final : public engine::game::ModelEntity
  {
  public:
    Bat( const std::shared_ptr< const engine::game::Model >& model,
         glm::vec3 roost, float phase );

  protected:
    auto update( double dt, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;

  private:
    glm::vec3 m_roost;
    float m_phase;
  };
}  // namespace chaingore
