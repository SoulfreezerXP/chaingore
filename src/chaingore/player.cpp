#include "chaingore/player.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "chaingore/combat.h"
#include "chaingore/inventory.h"
#include "engine/game/animation.h"
#include "engine/game/bone.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  namespace
  {
    constexpr float guardRaise = .06F;
    auto guardCost( int damage ) -> float
    {
      return static_cast< float >( damage ) * .0075F;
    }
    constexpr float rollCost = .20F;
  }  // namespace

  Player::Player( std::shared_ptr< const engine::game::Model > model )
      : CollidableModelEntity{ std::move( model ) }
  {
    // Turning the character must not change its footprint against a wall.
    setCollisionShapes(
        { engine::game::CollisionShape{ .m_dimensions = { 0.56F, 1.50F, 0.44F },
                                        .m_rotateWithEntity = false } } );
    const auto& bones = this->model().data().m_bones;
    const auto grip =
        std::ranges::find( bones, "ToolGrip", &engine::game::Bone::m_name );
    if ( grip == bones.end() || grip->m_parentIndex < 0 )
      throw std::invalid_argument( "Expected a parented ToolGrip" );

    m_gripBoneIndex = static_cast< std::size_t >( grip - bones.begin() );
    setAnimation( m_freeLoop );
  }

  auto Player::guardingAgainst( glm::vec3 direction ) const -> bool
  {
    if ( m_guardTime < guardRaise )
      return false;
    direction.y = 0.F;
    const glm::vec3 forward{ std::sin( rotation().y ), 0,
                             std::cos( rotation().y ) };
    return glm::dot( forward, direction ) < -.5F * glm::length( direction );
  }

  auto Player::guardShape( int damage, glm::vec3 direction ) const
      -> std::optional< engine::game::CollisionShape >
  {
    // The raised saw covers the chest ahead of the body. An exhausted
    // defender can only be hurt by a strike reaching the actual body.
    if ( !guardingAgainst( direction ) || m_stamina < guardCost( damage ) )
      return std::nullopt;
    return engine::game::CollisionShape{
        .m_position = { .11F, .32F, .40F },
        .m_dimensions = { 1.18F, .70F, .37F } };
  }

  auto Player::takeHit( int damage, glm::vec3 direction, float push )
      -> HitResult
  {
    if ( !m_body.alive() )
      return HitResult::Miss;
    // Cover the shoulder tuck but leave the landing exposed. The shorter
    // backstep keeps its own timing.
    if ( evading() )
    {
      const float protectedPhase =
          activeOverlayName().ends_with( "Roll" ) ? .60F : .50F;
      if ( m_actionPhase < protectedPhase )
        return HitResult::Miss;
    }
    if ( guardingAgainst( direction ) )
    {
      const auto cost = guardCost( damage );
      m_recoveryDelay = .65F;
      if ( m_stamina >= cost )
      {
        m_stamina -= cost;
        // Stop driving into the attacker and let the impact move us back.
        setVelocity( { 0.F, velocity().y, 0.F } );
        m_body.hit( 0, direction, .75F * push );
        playOverlay( "Guard_Hit", .025F );
        return HitResult::Blocked;
      }
      m_stamina = 0.F;
      m_guardTime = 0.F;
    }
    m_body.hit( damage, direction, push );
    m_wound = 1.F;
    if ( !m_body.alive() )
    {
      setVelocity( {} );
      stopAnimation();
      setAnimation( "Collapse", 0.F, false );
    }
    return HitResult::Wounded;
  }

  auto Player::hasChainsaw() const -> bool
  {
    const auto* weapon = m_inventory.equipped( Hand::Right );
    return weapon && *weapon == Item::Chainsaw;
  }

  auto Player::equipChainsaw() -> void
  {
    if ( hasChainsaw() )
      return;
    m_inventory.equipTwoHanded( Item::Chainsaw );
    toggleChainsaw();
  }

  auto Player::canStartAction() const -> bool
  {
    // The impact pose is feedback only, never a stun.
    return activeOverlayName().empty() || activeOverlayName() == "Guard_Hit";
  }

  auto Player::toggleChainsaw() -> void
  {
    if ( !hasChainsaw() || !canStartAction() )
      return;

    m_guardTime = 0.F;
    playOverlay( m_chainsawInHands ? "Stow" : "Draw", 0.06F,
                 m_chainsawInHands ? m_freeLoop : m_carryLoop );
    m_chainsawInHands = !m_chainsawInHands;
  }

  auto Player::startAction( std::string_view clip, float blendSeconds ) -> void
  {
    playOverlay( clip, blendSeconds );
    const auto& clips = model().data().m_animations;
    m_actionDuration =
        std::ranges::find( clips, clip, &engine::game::Animation::m_name )
            ->m_duration;
    m_actionPhase = 0.F;
    m_guardTime = 0.F;
    m_recoveryDelay = .45F;
  }

  auto Player::trySwing( Attack attack ) -> bool
  {
    const bool heavy = attack == Attack::Heavy;
    const float cost = heavy ? .22F : .085F;
    if ( !hasChainsaw() || !m_body.alive() || !canStartAction() ||
         m_stamina < cost )
      return false;
    if ( !m_chainsawInHands )
    {
      toggleChainsaw();
      return false;
    }
    startAction( heavy ? "Overhead_Windup" : "Swing_Left_Right" );
    m_releasedHeavy = false;
    m_stamina -= cost;
    return true;
  }

  auto Player::updateHeavyAttack( bool held ) -> bool
  {
    if ( activeOverlayName() != "Overhead_Windup" )
      return false;

    // Both clips meet at the raised blade. A tap commits immediately and
    // follows through as soon as the lift is complete.
    constexpr float raised = 1.F / 3.F;
    constexpr float full = raised + .6F;
    constexpr float epsilon = .00001F;
    m_releasedHeavy = m_releasedHeavy || !held;
    const bool charged = m_actionPhase + epsilon >= full;
    if ( m_actionPhase + epsilon < raised || ( !m_releasedHeavy && !charged ) )
      return false;

    const float charge =
        std::clamp( ( m_actionPhase - raised ) / ( full - raised ), 0.F, 1.F );
    m_heavyDamage = 50 + static_cast< int >( std::round( charge * 30.F ) );
    startAction( "Overhead", 0.F );
    return charged;
  }

  auto Player::isSwinging() const -> bool
  {
    return activeOverlayName() == "Swing_Left_Right" ||
           activeOverlayName() == "Overhead_Windup" ||
           activeOverlayName() == "Overhead";
  }

  auto Player::bladeDamage() const -> int
  {
    // The blade cuts during the downward arc, before it returns to carry.
    if ( activeOverlayName() == "Overhead" )
      return m_actionPhase >= .13F && m_actionPhase <= .57F ? m_heavyDamage : 0;
    return activeOverlayName() == "Swing_Left_Right" ? 20 : 0;
  }

  auto Player::guard( bool held, float dt ) -> void
  {
    if ( !held || !m_body.alive() || !hasChainsaw() || !canStartAction() ||
         m_stamina <= 0.F )
      m_guardTime = 0.F;
    else if ( !m_chainsawInHands )
      toggleChainsaw();
    else
      m_guardTime = std::min( guardRaise, m_guardTime + dt );
  }

  auto Player::evading() const -> bool
  {
    return activeOverlayName().ends_with( "Roll" ) ||
           activeOverlayName().ends_with( "Backstep" );
  }

  auto Player::evade() -> void
  {
    const float distance = glm::length( m_walkDirection );
    const bool roll = distance > .05F;
    const float cost = roll ? rollCost : .13F;
    if ( !m_body.alive() || !canStartAction() || m_stamina < cost )
      return;
    if ( roll )
    {
      m_evadeDirection = m_walkDirection / distance;
      startAction( m_chainsawInHands ? "Carry_Roll" : "Roll" );
    }
    else
    {
      const float heading = m_facingYaw.value_or( rotation().y );
      m_evadeDirection = { -std::sin( heading ), std::cos( heading ) };
      startAction( m_chainsawInHands ? "Carry_Backstep" : "Backstep" );
    }
    m_stamina -= cost;
  }

  auto Player::moveEvasion( float dt ) -> void
  {
    // Integrate a fixed travel curve through ordinary collision resolution.
    const bool roll = activeOverlayName().ends_with( "Roll" );
    const float range = roll ? 3.25F : 1.65F;
    const auto travel = []( float t ) -> float
    {
      // Start moving on the first tick and ease to rest before landing.
      const float u = std::clamp( t / .94F, 0.F, 1.F );
      return u * ( 1.F + u * ( 1.F - u ) );
    };
    const float step =
        range * ( travel( m_actionPhase ) -
                  travel( m_actionPhase - dt / m_actionDuration ) );
    const glm::vec3 heading{ m_evadeDirection.x, 0, -m_evadeDirection.y };
    setVelocity( heading * ( step / dt ) );
    setPosition( position() + heading * step );
    float yaw = rotation().y;
    if ( roll && m_actionPhase < .79F )
      yaw = std::atan2( heading.x, heading.z );
    else if ( m_facingYaw )
      yaw = *m_facingYaw;
    constexpr float full = 2.F * std::numbers::pi_v< float >;
    const float delta = std::remainder( yaw - rotation().y, full );
    setRotation(
        { 0, rotation().y + std::clamp( delta, -dt * 25.F, dt * 25.F ), 0 } );
    m_recoveryDelay = .30F;
  }

  auto Player::setGait( std::string_view freeLoop, std::string_view carryLoop,
                        float blendSeconds, float playbackSpeed ) -> void
  {
    m_freeLoop = freeLoop;
    m_carryLoop = carryLoop;
    setAnimation( m_chainsawInHands ? carryLoop : freeLoop, blendSeconds );
    setAnimationSpeed( playbackSpeed );
  }

  auto Player::placeChainsaw( engine::game::ModelEntity& chainsaw ) const -> void
  {
    chainsaw.placeAtBone( *this, m_gripBoneIndex );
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

  auto Player::setWalkDirection( glm::vec2 direction,
                                 std::optional< float > facingYaw ) -> void
  {
    m_walkDirection = direction;
    m_facingYaw = facingYaw;
  }

  auto Player::update( double deltaTime ) -> void
  {
    if ( !( deltaTime > 0.0 ) )
      return;

    const auto dt = static_cast< float >( deltaTime );
    m_wound = std::max( 0.F, m_wound - dt * 3.2F );
    m_body.recoil( *this, dt );
    if ( !m_body.alive() || mass() == 0.0F )
    {
      ModelEntity::update( deltaTime );

      return;
    }

    if ( evading() || isSwinging() )
      m_actionPhase += dt / m_actionDuration;
    if ( evading() )
    {
      moveEvasion( dt );
      ModelEntity::update( deltaTime );
      return;
    }
    const bool blocking = m_guardTime > 0.F;
    auto currentVelocity = velocity();

    auto direction = m_walkDirection;
    const auto directionLength = glm::length( direction );

    if ( directionLength > 1.0F )
      direction /= directionLength;

    // Walking controls XZ only. The vertical velocity and acceleration are
    // independent of movement input, ready for gravity and jumping.
    glm::vec2 horizontalVelocity{ currentVelocity.x, currentVelocity.z };
    const bool overhead = activeOverlayName() == "Overhead_Windup" ||
                          activeOverlayName() == "Overhead";
    const float speedLimit = activeOverlayName() == "Guard_Hit" ? 0.F
                             : blocking                         ? 1.8F
                             : overhead                         ? 1.55F
                                                                : m_walkSpeed;
    const float movementSpeed = std::min( m_walkSpeed, speedLimit );
    const glm::vec2 targetVelocity{ direction.x * movementSpeed,
                                    -direction.y * movementSpeed };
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

    // Strafing uses the supplied heading independently of movement and contact.
    if ( m_facingYaw )
      setRotation( { 0.0F, *m_facingYaw, 0.0F } );
    else if ( targetSpeed >= movingThreshold )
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
    constexpr float sprintThreshold = 5.F;

    // Charge an attack once on entry, independently of its clip length.
    const float drain = speed >= sprintThreshold ? .11F : 0.F;
    if ( drain > 0.F || isSwinging() )
    {
      m_stamina = std::max( 0.F, m_stamina - dt * drain );
      m_recoveryDelay = .45F;
    }
    else if ( m_recoveryDelay > 0.F )
      m_recoveryDelay -= dt;
    else
      m_stamina = std::min( 1.F, m_stamina + dt * ( blocking ? .075F : .24F ) );

    // At zero, let a held sprint recover one roll's worth of stamina.
    // Otherwise it would consume each new point on the very next tick.
    if ( m_stamina <= 0.F )
      m_winded = true;
    else if ( m_stamina >= rollCost )
      m_winded = false;

    const bool standing =
        targetSpeed < movingThreshold || speed < movingThreshold;
    if ( blocking )
      setGait( "Idle_Loop", standing ? "Guard_Idle" : "Guard_Walk", guardRaise,
               standing ? 1.F : speed );
    else if ( standing )
    {
      const float brakingTime =
          previousSpeed / std::max( 1.F, m_walkAcceleration );
      setGait( "Idle_Loop", "Carry_Idle", std::max( .10F, brakingTime ), 1.F );
    }
    else if ( targetSpeed < 2.0F )
    {
      setGait( "Walk_Loop", "Carry_Walk", 0.10F, speed );
    }
    else if ( targetSpeed < sprintThreshold )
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
