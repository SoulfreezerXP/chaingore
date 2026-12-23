#pragma once

#include <glm/ext/vector_float2.hpp>
#include <memory>

#include "engine/game/collidable_model_entity.h"

namespace engine::game
{
  struct Model;
}

namespace chaingore
{
  class Player : public engine::game::CollidableModelEntity
  {
  public:
    explicit Player( std::shared_ptr< const engine::game::Model > model );

    auto setWalkSpeed( float speed ) -> void;
    auto setWalkAcceleration( float acceleration ) -> void;

    // Horizontal input: +X right, second component forward (-Z).
    auto setWalkDirection( glm::vec2 direction ) -> void;

    auto update( double deltaTime ) -> void override;

  private:
    float m_walkSpeed{ 0.0F };
    float m_walkAcceleration{ 0.0F };
    glm::vec2 m_walkDirection{ 0.0F };
  };
}  // namespace chaingore
