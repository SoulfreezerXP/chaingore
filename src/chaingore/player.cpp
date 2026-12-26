#include "chaingore/player.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  Player::Player( std::shared_ptr< const engine::game::Model > model )
      : CollidableModelEntity{ std::move( model ) }
  {
    // Turning the character must not change its footprint against a wall.
    setCollisionShapes(
        { engine::game::CollisionShape{ .m_dimensions = { 0.56F, 1.50F, 0.44F },
                                        .m_rotateWithEntity = false } } );
    setAnimation( "Idle_Loop" );
  }

  auto Player::setWalkSpeed( float speed ) -> void
  {
    if ( !std::isfinite( speed ) || speed < 0.0F )
      throw std::invalid_argument(
          "Walk speed must be finite and non-negative" );

    m_walkSpeed = speed;
  }

  auto Player::setWalkAcceleration( float acceleration ) -> void
  {
    if ( !std::isfinite( acceleration ) || acceleration < 0.0F )
      throw std::invalid_argument(
          "Walk acceleration must be finite and non-negative" );

    m_walkAcceleration = acceleration;
  }

  auto Player::setWalkDirection( glm::vec2 direction ) -> void
  {
    m_walkDirection = direction;
  }

  auto Player::update( double deltaTime ) -> void
  {
    if ( !( deltaTime > 0.0 ) )
      return;

    if ( mass() == 0.0F )
    {
      ModelEntity::update( deltaTime );

      return;
    }

    const auto dt = static_cast< float >( deltaTime );
    const auto currentVelocity = velocity();

    auto direction = m_walkDirection;
    const auto directionLength = glm::length( direction );

    if ( directionLength > 1.0F )
      direction /= directionLength;

    // Walking controls XZ only. The vertical velocity and acceleration are
    // independent of movement input, ready for gravity and jumping.
    const glm::vec2 horizontalVelocity{ currentVelocity.x, currentVelocity.z };
    const glm::vec2 targetVelocity{ direction.x * m_walkSpeed,
                                    -direction.y * m_walkSpeed };

    const auto difference = targetVelocity - horizontalVelocity;
    const auto distance = glm::length( difference );
    glm::vec2 walkAcceleration{ 0.0F };

    if ( distance > 0.0F )
    {
      const auto rate = std::min( m_walkAcceleration, distance / dt );
      walkAcceleration = difference / distance * rate;
    }

    auto currentAcceleration = acceleration();
    const glm::vec2 previousAcceleration{ currentAcceleration.x,
                                          currentAcceleration.z };
    currentAcceleration.x = walkAcceleration.x;
    currentAcceleration.z = walkAcceleration.y;

    setAcceleration( currentAcceleration );

    // TODO: Add gravity and grounded jumping.
    // Exact integration for constant acceleration over this fixed tick.
    // Resolve movement after setting velocity so collisions can constrain it.
    setVelocity( currentVelocity + currentAcceleration * dt );
    setPosition( position() + currentVelocity * dt +
                 currentAcceleration * ( 0.5F * dt * dt ) );

    // Use the velocity left by collision resolution, including wall sliding.
    const auto motion = velocity();
    const float speed = std::hypot( motion.x, motion.z );
    constexpr float movingThreshold = 0.05F;
    if ( speed >= movingThreshold )
    {
      constexpr float turnRate = 12.0F;
      constexpr float fullTurn = 2.0F * std::numbers::pi_v< float >;
      const float yaw = rotation().y;
      const float turn =
          std::remainder( std::atan2( motion.x, motion.z ) - yaw, fullTurn );
      const float step = std::clamp( turn, -turnRate * dt, turnRate * dt );
      setRotation( { 0.0F, std::remainder( yaw + step, fullTurn ), 0.0F } );
    }

    // Choose the gait from intent. Only the stride rate follows actual speed.
    const float targetSpeed = glm::length( targetVelocity );
    const float previousSpeed = glm::length( horizontalVelocity );
    // A tiny residual velocity after contact is not a change of direction.
    const bool reversing =
        previousSpeed >= movingThreshold &&
        glm::dot( horizontalVelocity, targetVelocity ) < 0.0F;
    if ( targetSpeed < movingThreshold ||
         ( speed < movingThreshold && !reversing ) )
    {
      // Releasing exactly at the zero-speed tick of a turn also ends a stride.
      if ( previousSpeed >= movingThreshold ||
           glm::length( previousAcceleration ) * dt >= movingThreshold )
      {
        // Fade straight into idle over the braking time, even from a sprint.
        const float brakingTime =
            speed >= movingThreshold && m_walkAcceleration > 0.0F
                ? previousSpeed / m_walkAcceleration
                : 0.0F;
        setAnimation( "Idle_Loop", std::max( 0.15F, brakingTime ) );
        setAnimationSpeed( 1.0F );
      }
    }
    else if ( targetSpeed < 2.0F )
    {
      setAnimation( "Walk_Loop", 0.10F );
      setAnimationSpeed( speed );
    }
    else if ( targetSpeed < 6.5F )
    {
      setAnimation( "Jog_Fwd_Loop", 0.12F );
      setAnimationSpeed( speed / 5.8F );
    }
    else
    {
      setAnimation( "Sprint_Loop", 0.12F );
      setAnimationSpeed( speed / 8.9F );
    }
    ModelEntity::update( deltaTime );
  }
}  // namespace chaingore
