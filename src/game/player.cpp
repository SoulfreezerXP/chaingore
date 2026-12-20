#include "game/player.h"

#include <glm/ext/vector_float2.hpp>

#include "engine/renderer.h"

namespace game
{
  auto Player::setWalkSpeed( float speed ) -> void
  {
    m_walkSpeed = speed;
  }

  auto Player::setWalkDirection( glm::vec2 direction ) -> void
  {
    m_walkDirection = direction;
  }

  auto Player::update( double ) -> void
  {
  }

  auto Player::draw( engine::Renderer& ) const -> void
  {
  }
}  // namespace game
