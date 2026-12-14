#include "game/objects/player/Player.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include "engine/ActionQueue.h"

namespace game
{
Player::Player() : GameObject( kId )
{
}

auto Player::initialize() -> void
{
  m_position = { 304.0, 164.0, 0.0 };
  m_width = 32.0;
  m_height = 32.0;
}

auto Player::addCommand( const engine::Command& command ) -> void
{
  if ( command.action == kMove )
  {
    m_direction = command.value;
  }
}

auto Player::update( double deltaTime ) -> void
{
  const auto length = glm::length( m_direction );
  if ( length == 0.0 )
  {
    m_animation.reset();
    return;
  }

  constexpr double speed = 140.0;
  const auto step = m_direction * ( speed * deltaTime / length );
  m_position.x = std::clamp( m_position.x + step.x, 0.0, 640.0 - m_width );
  m_position.y = std::clamp( m_position.y + step.y, 0.0, 360.0 - m_height );
  m_rotation = std::atan2( m_direction.y, m_direction.x );
  m_animation.update( deltaTime );
}

auto Player::draw( engine::RenderQueue& renderQueue ) -> void
{
  const auto frameId = glm::length( m_direction ) == 0.0
                           ? kFrameIds.front()
                           : m_animation.getFrameId();
  renderQueue.addQuad( { .position = m_position,
                         .width = m_width,
                         .height = m_height,
                         .rotation = m_rotation,
                         .frameId = frameId,
                         .renderType = engine::RenderType::Transparent },
                       m_renderLayerID );
}
}  // namespace game
