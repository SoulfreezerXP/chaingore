#include "chaingore/player.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "engine/game/bone.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"
#include "engine/game/model.h"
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
    const auto& nodes = this->model().data().m_bones;
    const auto grip =
        std::ranges::find( nodes, "ToolGrip", &engine::game::Bone::m_name );
    if ( grip == nodes.end() || grip->m_parent < 0 )
      throw std::invalid_argument( "Expected a parented ToolGrip" );

    m_grip = static_cast< std::size_t >( grip - nodes.begin() );
    setAnimation( m_freeLoop );
  }

  auto Player::toggleChainsaw() -> void
  {
    if ( !activeOverlay().empty() )
      return;

    playOverlay( m_inHands ? "Stow" : "Draw", 0.06F,
                 m_inHands ? m_freeLoop : m_carryLoop );
    m_inHands = !m_inHands;
  }

  auto Player::trySwing() -> bool
  {
    if ( !activeOverlay().empty() )
      return false;

    if ( !m_inHands )
    {
      toggleChainsaw();
      return false;
    }

    playOverlay( "Swing_Left_Right", 0.08F );
    return true;
  }

  auto Player::swinging() const -> bool
  {
    return activeOverlay() == "Swing_Left_Right";
  }

  auto Player::setGait( std::string_view free, std::string_view carrying,
                        float fade, float rate ) -> void
  {
    m_freeLoop = free;
    m_carryLoop = carrying;
    setAnimation( m_inHands ? carrying : free, fade );
    setAnimationSpeed( rate );
  }

  auto Player::placeChainsaw( engine::game::ModelEntity& saw ) const -> void
  {
    // Follow the marker through its animated ancestors, including gait bob.
    const auto pose = bonePose();
    const auto& bones = model().data().m_bones;
    auto grip = pose[ m_grip ];
    auto parent = bones[ m_grip ].m_parent;
    while ( parent >= 0 )
    {
      const auto index = static_cast< std::size_t >( parent );
      const auto& joint = pose[ index ];
      grip.m_translation = joint.m_translation +
                           joint.m_rotation * ( joint.m_scale * grip.m_translation );
      grip.m_rotation = joint.m_rotation * grip.m_rotation;
      parent = bones[ index ].m_parent;
    }
    const auto angles = rotation();
    const auto body = glm::eulerAngleYXZ( angles.y, angles.x, angles.z );
    const auto tool = body * glm::mat4_cast( grip.m_rotation );
    const auto offset = grip.m_translation - model().localCenter();
    saw.setPosition( position() + glm::mat3{ body } * offset +
                     glm::mat3{ tool } * saw.model().localCenter() );
    glm::vec3 orientation{};
    glm::extractEulerAngleYXZ( tool, orientation.y, orientation.x,
                               orientation.z );
    saw.setRotation( orientation );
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
    auto currentVelocity = velocity();

    auto direction = m_walkDirection;
    const auto directionLength = glm::length( direction );

    if ( directionLength > 1.0F )
      direction /= directionLength;

    // Walking controls XZ only. The vertical velocity and acceleration are
    // independent of movement input, ready for gravity and jumping.
    glm::vec2 horizontalVelocity{ currentVelocity.x, currentVelocity.z };
    const glm::vec2 targetVelocity{ direction.x * m_walkSpeed,
                                    -direction.y * m_walkSpeed };
    const float previousSpeed = glm::length( horizontalVelocity );
    const float targetSpeed = glm::length( targetVelocity );
    constexpr float movingThreshold = 0.05F;

    // Cancel momentum opposing the input, preserving motion along a wall.
    if ( targetSpeed >= movingThreshold )
    {
      const auto heading = targetVelocity / targetSpeed;
      const float forwardSpeed = glm::dot( horizontalVelocity, heading );
      if ( forwardSpeed < 0.0F )
      {
        horizontalVelocity -= heading * forwardSpeed;
        currentVelocity.x = horizontalVelocity.x;
        currentVelocity.z = horizontalVelocity.y;
      }
    }

    const auto difference = targetVelocity - horizontalVelocity;
    const auto distance = glm::length( difference );
    glm::vec2 walkAcceleration{ 0.0F };

    if ( distance > 0.0F )
    {
      const auto rate = std::min( m_walkAcceleration, distance / dt );
      walkAcceleration = difference / distance * rate;
    }

    auto currentAcceleration = acceleration();
    currentAcceleration.x = walkAcceleration.x;
    currentAcceleration.z = walkAcceleration.y;

    setAcceleration( currentAcceleration );

    // TODO: Add gravity and grounded jumping.
    // Exact integration for constant acceleration over this fixed tick.
    // Resolve movement after setting velocity so collisions can constrain it.
    setVelocity( currentVelocity + currentAcceleration * dt );
    setPosition( position() + currentVelocity * dt +
                 currentAcceleration * ( 0.5F * dt * dt ) );

    // Turn with the input, independently of braking and contact normals.
    if ( targetSpeed >= movingThreshold )
    {
      constexpr float turnRate = std::numbers::pi_v< float > / 0.10F;
      constexpr float fullTurn = 2.0F * std::numbers::pi_v< float >;
      const float yaw = rotation().y;
      const float turn = std::remainder(
          std::atan2( targetVelocity.x, targetVelocity.y ) - yaw, fullTurn );
      const float step = std::clamp( turn, -turnRate * dt, turnRate * dt );
      setRotation( { 0.0F, std::remainder( yaw + step, fullTurn ), 0.0F } );
    }

    // Choose the gait from intent. Only the stride rate follows actual speed.
    const auto motion = velocity();
    const float speed = std::hypot( motion.x, motion.z );
    if ( targetSpeed < movingThreshold || speed < movingThreshold )
    {
      if ( previousSpeed >= movingThreshold )
      {
        // Fade straight into idle over the braking time, even from a sprint.
        const float brakingTime =
            speed >= movingThreshold && m_walkAcceleration > 0.0F
                ? previousSpeed / m_walkAcceleration
                : 0.0F;
        setGait( "Idle_Loop", "Carry_Idle", std::max( 0.10F, brakingTime ), 1.0F );
      }
    }
    else if ( targetSpeed < 2.0F )
    {
      setGait( "Walk_Loop", "Carry_Walk", 0.10F, speed );
    }
    else if ( targetSpeed < 5.0F )
    {
      setGait( "Jog_Fwd_Loop", "Carry_Jog", 0.12F, speed / 5.8F );
    }
    else
    {
      setGait( "Sprint_Loop", "Carry_Sprint", 0.12F, speed / 8.9F );
    }
    ModelEntity::update( deltaTime );
  }
}  // namespace chaingore
