#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/model_entity.h"

namespace chaingore
{
  class Bat final : public engine::game_ext::ModelEntity
  {
  public:
    Bat( const std::shared_ptr< const engine::game::Model >& model,
         glm::vec3 roost, float phase );

  protected:
    auto update( double dt, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;

  private:
    glm::vec3 m_roost;
    float m_phase;
  };
}  // namespace chaingore
