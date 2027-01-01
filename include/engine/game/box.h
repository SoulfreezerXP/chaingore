#pragma once

#include <glm/ext/vector_float3.hpp>

#include "engine/game/entity.h"
#include "engine/game/entity_state.h"

namespace engine::game
{
  class Box : public Entity
  {
  public:
    explicit Box( EntityState initial, glm::vec3 color = glm::vec3{ 1.F } );

  protected:
    auto draw( DrawInterface& renderer, const RenderStates& states ) const
        -> void override;

  private:
    glm::vec3 m_color;
  };
}  // namespace engine::game
