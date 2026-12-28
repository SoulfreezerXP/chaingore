#include "wildlife.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <numbers>
#include <utility>

#include "chaingore/level_sounds.h"
#include "chaingore/player.h"
#include "engine/game/entity.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  Raven::Raven( std::shared_ptr< const engine::game::Model > model,
                const Player& player, const LevelSounds& sounds,
                glm::vec3 roost, int index )
      : ModelEntity{ std::move( model ) },
        m_player{ player },
        m_sounds{ sounds },
        m_roost{ roost },
        m_index{ index },
        m_time{ -.092F * static_cast< float >( index ) }
  {
    setAnimation( "Perch", 0 );
    setAnimationSpeed( .86F + .08F * static_cast< float >( index ) );
    setRotation( { 0, 1.24F + .18F * static_cast< float >( index ), 0 } );
  }

  auto Raven::update( double deltaTime ) -> void
  {
    ModelEntity::update( deltaTime );
    if ( !m_startled )
    {
      const auto offset = m_player.position() - m_roost;
      if ( std::hypot( offset.x, offset.z ) > 6.6F )
        return;
      m_startled = true;
      setUpdatePolicy( engine::game::UpdatePolicy::Always );
      if ( m_index == 0 )
        m_sounds.playRavens();
    }

    const auto dt = static_cast< float >( deltaTime );
    if ( m_time <= 0 && m_time + dt > 0 )
    {
      detachFromParent();
      setAnimation( "Fly", .11F );
    }
    m_time += dt;
    if ( m_time <= 0 )
      return;

    const float spread = .21F * static_cast< float >( m_index - 2 );
    const float yaw = 1.12F + spread - .21F * std::sin( m_time * 1.6F );
    const float speed = std::min( 7.F, 2.6F + 4.F * m_time );
    // Push off the ridge, skim the slope, then climb out over the yard.
    const float climb = 2.7F * std::exp( -6.F * m_time ) - .66F +
                        .11F * static_cast< float >( m_index ) +
                        std::clamp( ( m_time - .85F ) * 2.F, 0.F, 3.F );
    setRotation( { -std::atan2( climb, speed ) * .64F, yaw,
                   .19F * std::cos( m_time * 1.6F ) } );
    setPosition( position() + dt * glm::vec3{ std::sin( yaw ) * speed, climb,
                                              std::cos( yaw ) * speed } );
    setOpacity( std::clamp( 5.F - m_time, 0.F, 1.F ) );
    if ( m_time >= 5.F )
    {
      setVisible( false );
      setUpdatePolicy( engine::game::UpdatePolicy::Never );
    }
  }

  Bat::Bat( std::shared_ptr< const engine::game::Model > model, glm::vec3 tree,
            int index )
      : ModelEntity{ std::move( model ) },
        m_center{ tree + glm::vec3{ 0,
                                    2.4F + .38F * static_cast< float >( index ),
                                    0 } },
        m_phase{ 1.57F * static_cast< float >( index ) },
        m_speed{ 1.85F + .17F * static_cast< float >( index ) }
  {
    setAnimation( "Fly", 0 );
    setAnimationSpeed( m_speed * .48F );
    orbit();
  }

  auto Bat::update( double deltaTime ) -> void
  {
    ModelEntity::update( deltaTime );
    m_phase = std::fmod( m_phase + m_speed * static_cast< float >( deltaTime ),
                         2.F * std::numbers::pi_v< float > );
    orbit();
  }

  auto Bat::orbit() -> void
  {
    const float x = 2.3F * std::sin( m_phase );
    const float z = 1.85F * std::cos( m_phase );
    const float wave = 3.F * m_phase;
    setPosition( m_center + glm::vec3{ x, .39F * std::sin( wave ), z } );
    setRotation( { -.48F * std::cos( wave ),
                   std::atan2( 2.3F * std::cos( m_phase ),
                               -1.85F * std::sin( m_phase ) ),
                   -.46F + .18F * std::sin( wave ) } );
  }
}  // namespace chaingore
