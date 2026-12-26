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

#include "engine/game/animation.h"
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
    if ( grip == nodes.end() || grip->m_parent >= 0 )
      throw std::invalid_argument( "Expected a model-space ToolGrip" );

    m_grip = static_cast< std::size_t >( grip - nodes.begin() );
    setAnimation( "Idle_Loop" );
  }

  auto Player::toggleChainsaw() -> void
  {
    if ( m_transitionTime > 0.0 )
      return;

    const std::string_view action = m_inHands ? "Stow" : "Draw";
    const auto& clips = model().data().m_animations;
    const auto clip =
        std::ranges::find( clips, action, &engine::game::Animation::m_name );
    if ( clip == clips.end() )
      throw std::invalid_argument( "Missing chainsaw transition" );

    setAnimation( action, 0.12F, false );
    setAnimationSpeed( 1.0F );
    m_transitionTime = static_cast< double >( clip->m_duration );
    m_inHands = !m_inHands;
  }

  auto Player::placeChainsaw( engine::game::ModelEntity& saw ) const -> void
  {
    // The marker is authored in model space. The saw's origin is its rear grip.
    // Both entities are placed by the centre of their reference bounds.
    const auto& grip = bonePose()[ m_grip ];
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

    // Plant the feet while the player moves the saw around the shoulder.
    if ( m_transitionTime > 0.0 )
    {
      setVelocity( { 0.0F, velocity().y, 0.0F } );
      setAcceleration( { 0.0F, acceleration().y, 0.0F } );
      ModelEntity::update( deltaTime );
      m_transitionTime -= deltaTime;
      if ( m_transitionTime <= 0.0 )
        setAnimation( m_inHands ? "Carry_Idle" : "Idle_Loop", 0.06F );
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
        setAnimation( m_inHands ? "Carry_Idle" : "Idle_Loop",
                      std::max( 0.10F, brakingTime ) );
        setAnimationSpeed( 1.0F );
      }
    }
    else if ( targetSpeed < 2.0F )
    {
      setAnimation( m_inHands ? "Carry_Walk" : "Walk_Loop", 0.10F );
      setAnimationSpeed( speed );
    }
    else if ( targetSpeed < 6.5F )
    {
      setAnimation( m_inHands ? "Carry_Jog" : "Jog_Fwd_Loop", 0.12F );
      setAnimationSpeed( speed / 5.8F );
    }
    else
    {
      setAnimation( m_inHands ? "Carry_Sprint" : "Sprint_Loop", 0.12F );
      setAnimationSpeed( speed / 8.9F );
    }
    ModelEntity::update( deltaTime );
  }
}  // namespace chaingore
