#pragma once

#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <memory>

#include "engine/game/collidable_model_entity.h"

namespace engine::game
{
  struct Model;
  class ModelEntity;
}  // namespace engine::game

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

    auto toggleChainsaw() -> void;
    auto placeChainsaw( engine::game::ModelEntity& saw ) const -> void;
    auto update( double deltaTime ) -> void override;

  private:
    std::size_t m_grip{};
    double m_transitionTime{};
    bool m_inHands{};
    float m_walkSpeed{ 0.0F };
    float m_walkAcceleration{ 0.0F };
    glm::vec2 m_walkDirection{ 0.0F };
  };
}  // namespace chaingore
