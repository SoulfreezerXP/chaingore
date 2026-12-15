#include "game/objects/player/Player.h"

#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>

#include "engine/ActionQueue.h"
#include "engine/GameObject.h"
#include "engine/RenderQueue.h"

namespace game
{
Player::Player() : GameObject( kId )
{
}

auto Player::initialize() -> void
{
  setPosition( { 304.0, 164.0, 0.0 } );
  setWidth( 32.0 );
  setHeight( 32.0 );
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
  auto position = getPosition();
  position.x = std::clamp( position.x + step.x, 0.0, 640.0 - getWidth() );
  position.y = std::clamp( position.y + step.y, 0.0, 360.0 - getHeight() );
  setPosition( position );
  setRotation( std::atan2( m_direction.y, m_direction.x ) );
  m_animation.update( deltaTime );
}

auto Player::draw( engine::RenderQueue& renderQueue, double alpha ) -> void
{
  const auto frameId = glm::length( m_direction ) == 0.0
                           ? kFrameIds.front()
                           : m_animation.getFrameId();
  renderQueue.addQuad( { .position = getRenderPosition( alpha ),
                         .width = getWidth(),
                         .height = getHeight(),
                         .rotation = getRotation(),
                         .frameId = frameId,
                         .renderType = engine::RenderType::Transparent },
                       getRenderLayerId() );
}
}  // namespace game
