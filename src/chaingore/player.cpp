#include "player.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>
#include <vector>

#include "combat.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/trigger_message.h"
#include "player_controls.h"
#include "trigger_context.h"
#include "weapon.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    constexpr glm::vec3 up{ 0, 1, 0 }, forward{ 0, 0, 1 };
    constexpr float pi = std::numbers::pi_v< float >;
    constexpr float guardRaise = .06F;
    constexpr float rollCost = .20F;
    constexpr float actionBuffer = .125F;
    constexpr float acceleration = 110.F;

    auto strafing( const PlayerInput& input ) -> bool
    {
      return input.m_locked ||
             ( !input.m_freeTurn && input.m_view == View::Perspective );
    }

    auto worldDirection( const PlayerInput& input, glm::vec2 movement )
        -> glm::vec3
    {
      // Undo the screen-space foreshortening of the overview lenses.
      const float magnitude = std::min( 1.F, glm::length( movement ) );
      if ( magnitude == 0.F )
        return {};
      if ( input.m_view == View::Isometric || input.m_view == View::Telephoto )
        movement.x *= std::sin( input.m_pitch );
      movement = glm::normalize( movement ) * magnitude;
      return glm::angleAxis( pi + input.m_yaw, up ) *
             glm::vec3{ -movement.x, 0, movement.y };
    }

    auto turn( UpdateState& newState, float goal, float limit ) -> void
    {
      const auto facing = newState.transform().m_rotation * forward;
      const float yaw = std::atan2( facing.x, facing.z );
      const float angle = std::remainder( goal - yaw, 2.F * pi );
      newState.setRotation(
          glm::angleAxis( yaw + std::clamp( angle, -limit, limit ), up ) );
    }

    auto spawnState( const engine::game::Model& model, glm::vec3 spawn )
        -> EntityState
    {
      auto state = standing( model, spawn,
                             model.getAnimationIdByName( "Idle_Loop" ), 80.F );
      state.m_transform.m_rotation = glm::angleAxis( -.5F * pi, up );
      state.m_updatePolicy = UpdatePolicy::Always;
      return state;
    }
    auto horizontal( PhysicsState& body, glm::vec3 speed ) -> void
    {
      body.m_velocity.x = speed.x;
      body.m_velocity.z = speed.z;
    }
  }  // namespace

  Player::Player( const std::shared_ptr< const engine::game::Model >& model,
                  glm::vec3 spawn, const PlayerInput& input,
                  TriggerContexts& contexts, Feedback& feedback )
      : ModelEntity{ model, spawnState( *model, spawn ) },
        m_input{ input },
        m_contexts{ contexts },
        m_feedback{ feedback },
        m_grip{ getBoneIdByName( "ToolGrip" ) },
        m_free{ .m_idle = getAnimationIdByName( "Idle_Loop" ),
                .m_walk = getAnimationIdByName( "Walk_Loop" ),
                .m_jog = getAnimationIdByName( "Jog_Fwd_Loop" ),
                .m_sprint = getAnimationIdByName( "Sprint_Loop" ),
                .m_roll = getAnimationIdByName( "Roll" ),
                .m_step = getAnimationIdByName( "Backstep" ) },
        m_carry{ .m_idle = getAnimationIdByName( "Carry_Idle" ),
                 .m_walk = getAnimationIdByName( "Carry_Walk" ),
                 .m_jog = getAnimationIdByName( "Carry_Jog" ),
                 .m_sprint = getAnimationIdByName( "Carry_Sprint" ),
                 .m_roll = getAnimationIdByName( "Carry_Roll" ),
                 .m_step = getAnimationIdByName( "Carry_Backstep" ) },
        m_draw{ getAnimationIdByName( "Draw" ) },
        m_stow{ getAnimationIdByName( "Stow" ) },
        m_light{ getAnimationIdByName( "Swing_Left_Right" ) },
        m_windup{ getAnimationIdByName( "Overhead_Windup" ) },
        m_heavy{ getAnimationIdByName( "Overhead" ) },
        m_guard{ getAnimationIdByName( "Guard_Idle" ) },
        m_brace{ getAnimationIdByName( "Guard_Walk" ) },
        m_block{ getAnimationIdByName( "Guard_Hit" ) },
        m_fall{ getAnimationIdByName( "Collapse" ) }
  {
  }

  auto Player::start( UpdateState& newState, Action action, Clip clip ) -> void
  {
    m_action = action;
    m_phase = 0.F;
    if ( action != Action::Blocked )
      m_guardTime = 0.F;
    const auto fade = action == Action::Overhead  ? 0.F
                      : action == Action::Blocked ? .025F
                                                  : .06F;
    playOverlay( newState, clip, fade );
  }

  auto Player::toggleSaw( UpdateState& newState ) -> void
  {
    m_status.m_equipped = !m_status.m_equipped;
    start( newState, m_status.m_equipped ? Action::Draw : Action::Stow,
           m_status.m_equipped ? m_draw : m_stow );
  }

  auto Player::charge( UpdateState& newState ) -> void
  {
    constexpr float raised = 1.F / 3.F;
    constexpr float full = raised + .6F;
    const bool charged = m_phase + .00001F >= full;
    m_released |= !m_input.m_charge;
    if ( !charged && ( !m_released || m_phase + .00001F < raised ) )
      return;
    const auto amount = std::clamp( ( m_phase - raised ) / .6F, 0.F, 1.F );
    m_damage = 50 + static_cast< int >( std::round( 30.F * amount ) );
    start( newState, Action::Overhead, m_heavy );
    if ( charged )
      m_feedback.push_back( { .m_effect = Effect::Swing, .m_actor = id() } );
  }

  auto Player::decide( UpdateState& newState, float dt ) -> void
  {
    const auto& input = m_input;
    if ( !m_blocks.empty() )
      start( newState, Action::Blocked, m_block );
    const bool ready = m_action == Action::Free || m_action == Action::Blocked;
    if ( input.m_clearAttack )
      m_queued = Cut::None;
    if ( input.m_clearDodge )
      m_dodgeBuffer = 0.F;
    if ( input.m_attack != Cut::None )
    {
      m_queued = input.m_attack;
      m_buffer = actionBuffer;
    }
    if ( input.m_dodge )
    {
      m_dodgeBuffer = actionBuffer;
      m_dodgeDirection = input.m_movement;
    }
    if ( !ready )
    {
      m_dodgeBuffer -= dt;
      if ( m_action != Action::Draw )
      {
        m_buffer -= dt;
        if ( m_buffer <= 0.F )
          m_queued = Cut::None;
      }
      if ( m_action == Action::Charge )
        charge( newState );
      return;
    }
    if ( input.m_toggleSaw && m_weapon )
    {
      toggleSaw( newState );
      return;
    }
    if ( m_dodgeBuffer > 0.F )
    {
      m_dodgeBuffer = 0.F;
      m_queued = Cut::None;
      const auto direction = worldDirection( input, m_dodgeDirection );
      const bool roll = glm::length( direction ) > .05F;
      const float cost = roll ? rollCost : .13F;
      if ( m_status.m_stamina >= cost )
      {
        const auto& gait = m_status.m_equipped ? m_carry : m_free;
        const auto rotation = strafing( input )
                                  ? glm::angleAxis( pi + input.m_yaw, up )
                                  : newState.transform().m_rotation;
        m_escape = roll ? glm::normalize( direction ) : -( rotation * forward );
        start( newState, roll ? Action::Roll : Action::Backstep,
               roll ? gait.m_roll : gait.m_step );
        m_status.m_stamina -= cost;
        return;
      }
    }

    const bool heavy = m_queued == Cut::Heavy;
    const float cost = heavy ? .22F : .085F;
    const bool attack = ( m_queued != Cut::None || input.m_repeatLight ) &&
                        m_status.m_stamina >= cost;
    const bool guard = input.m_guard && m_status.m_stamina > 0.F;
    if ( m_weapon && !m_status.m_equipped && ( attack || guard ) )
    {
      toggleSaw( newState );
      return;
    }
    m_queued = Cut::None;
    if ( m_status.m_equipped && attack )
    {
      m_status.m_stamina -= cost;
      m_damage = 20;
      m_released = !input.m_charge;
      start( newState, heavy ? Action::Charge : Action::Swing,
             heavy ? m_windup : m_light );
      m_feedback.push_back( { .m_effect = Effect::Swing, .m_actor = id() } );
    }
    else
      m_guardTime = m_status.m_equipped && guard
                        ? std::min( guardRaise, m_guardTime + dt )
                        : 0.F;
  }

  auto Player::evade( UpdateState& newState, float dt ) -> void
  {
    const bool roll = m_action == Action::Roll;
    const auto& overlay = newState.animation().m_overlay;
    if ( !overlay )
      throw std::logic_error( "Evasion requires a motion clip" );
    const auto clip = overlay->m_clipIndex;
    const auto phase = m_phase + dt / animationDuration( clip );
    const auto travel = []( float t ) -> float
    {
      const auto u = std::clamp( t / .94F, 0.F, 1.F );
      return u * ( 1.F + u * ( 1.F - u ) );
    };
    const float range = roll ? 3.25F : 1.65F;
    horizontal(
        newState.physics(),
        m_escape * ( range * ( travel( phase ) - travel( m_phase ) ) / dt ) );
    if ( roll && phase < .79F )
      turn( newState, std::atan2( m_escape.x, m_escape.z ), 25.F * dt );
    else if ( strafing( m_input ) )
      turn( newState, pi + m_input.m_yaw, 25.F * dt );
    m_regenDelay = .30F;
  }

  auto Player::stamina( float speed, float dt ) -> void
  {
    auto& value = m_status.m_stamina;
    if ( speed >= 5.F || m_status.m_cutting )
    {
      if ( speed >= 5.F )
        value = std::max( 0.F, value - .11F * dt );
      m_regenDelay = .45F;
    }
    else if ( m_regenDelay > 0.F )
      m_regenDelay -= dt;
    else
      value =
          std::min( 1.F, value + dt * ( m_guardTime > 0.F ? .075F : .24F ) );
    if ( value <= 0.F )
      m_winded = true;
    else if ( value >= rollCost )
      m_winded = false;
  }

  auto Player::move( UpdateState& newState, glm::vec3 direction, float dt )
      -> void
  {
    auto& motion = newState.physics();
    motion.m_acceleration = {};
    if ( m_action == Action::Roll || m_action == Action::Backstep )
    {
      evade( newState, dt );
      return;
    }
    auto velocity = glm::vec3{ motion.m_velocity.x, 0, motion.m_velocity.z };
    const auto previous = glm::length( velocity );
    const bool sprint =
        m_input.m_sprint && !m_winded && m_status.m_stamina > 0.F;
    const bool guard = m_guardTime > 0.F;
    const bool heavy =
        m_action == Action::Charge || m_action == Action::Overhead;
    const float limit = m_action == Action::Blocked ? 0.F
                        : guard                     ? 1.8F
                        : heavy                     ? 1.55F
                        : m_input.m_walk            ? 1.9F
                        : sprint                    ? 6.F
                                                    : 4.6F;
    const auto target = direction * limit;
    const auto requested = glm::length( target );
    if ( m_recoil > 0.F )
    {
      velocity *= std::exp( -9.F * dt );
      m_recoil -= dt;
    }
    else
    {
      if ( requested >= .05F )
      {
        // Cancel only motion opposing input, preserving a slide along a wall.
        const auto heading = target / requested;
        velocity -= std::min( 0.F, glm::dot( velocity, heading ) ) * heading;
      }
      const auto delta = target - velocity;
      motion.m_acceleration =
          delta / std::max( dt, glm::length( delta ) / acceleration );
    }
    horizontal( motion, velocity );
    if ( strafing( m_input ) )
      newState.setRotation( glm::angleAxis( pi + m_input.m_yaw, up ) );
    else if ( requested >= .05F )
      turn( newState, std::atan2( target.x, target.z ), 10.F * pi * dt );

    // Physics integrates after update. Predict the stride rate for this tick.
    const auto speed = glm::length( velocity + motion.m_acceleration * dt );
    stamina( speed, dt );
    const auto& gait = m_status.m_equipped ? m_carry : m_free;
    const bool idle = requested < .05F || speed < .05F;
    const auto& base = newState.animation();
    const auto oldClip = base.m_clipIndex;
    const auto time = base.m_timeSeconds;
    if ( guard )
      setAnimation( newState, idle ? m_guard : m_brace, idle ? 1.F : speed,
                    guardRaise );
    else if ( idle )
      setAnimation( newState, gait.m_idle, 1.F,
                    std::max( .10F, previous / acceleration ) );
    else if ( requested < 2.F )
      setAnimation( newState, gait.m_walk, speed, .10F );
    else if ( requested < 5.F )
      setAnimation( newState, gait.m_jog, speed / 5.8F, .12F );
    else
      setAnimation( newState, gait.m_sprint, speed / 8.9F, .12F );
    if ( ( m_action == Action::Draw || m_action == Action::Stow ) &&
         m_phase == 0.F )
      newState.setAnimationTime( time * animationDuration( base.m_clipIndex ) /
                                 animationDuration( oldClip ) );
  }

  auto Player::blade( UpdateState& newState ) -> void
  {
    const auto active =
        m_action == Action::Swing ||
        ( m_action == Action::Overhead && m_phase >= .13F && m_phase <= .57F );
    const auto direction = newState.transform().m_rotation * forward;
    std::optional< Attack > attack;
    if ( active && m_status.m_health )
      attack = Attack{ .m_weapon = m_weapon->kind(),
                       .m_damage = m_damage,
                       .m_impulse = 170.F,
                       .m_direction = direction,
                       .m_attacker = id() };
    m_weapon->swing( attack, m_status.m_cutting, m_guardTime >= guardRaise );
  }

  auto Player::equip( Level& level, WeaponEntity& weapon ) -> void
  {
    if ( m_weapon )
      throw std::logic_error( "Release the current weapon first" );
    weapon.attach( level, id(), m_grip );
    m_weapon = &weapon;
    m_status.m_hasSaw = weapon.kind() == Weapon::Saw;
    m_pickup = 0;
    m_drawPending = true;
  }

  auto Player::dropWeapon( Level& level ) -> WeaponEntity&
  {
    if ( !m_weapon )
      throw std::logic_error( "Player has no weapon" );
    m_weapon->drop( level );
    m_drawPending = false;
    m_status.m_equipped = m_status.m_hasSaw = m_status.m_motorRunning =
        m_status.m_cutting = false;
    m_guardTime = 0;
    m_queued = Cut::None;
    m_action = Action::Free;
    return *std::exchange( m_weapon, nullptr );
  }

  auto Player::update( double seconds, const Level& level,
                       const EntityState& oldState, UpdateState& newState )
      -> void
  {
    const auto dt = static_cast< float >( seconds );
    if ( dt <= 0.F )
      return;
    // A block is decided in onTrigger. Reply on the next update, when the
    // level accepts signals again, including simultaneous attackers.
    for ( const auto& block : m_blocks )
      m_contexts.send( level, block.m_attacker, block.m_reply );
    if ( !m_status.m_health )
    {
      m_action = Action::Fall;
      newState.clearOverlay();
      setAnimation( newState, m_fall );
      newState.setAnimationRepeat( false );
      newState.physics() = {};
      newState.setAllCollisionShapesAttribute( CollisionShapeAttribute::Solid,
                                               false );
    }
    else
    {
      if ( std::exchange( m_drawPending, false ) )
        toggleSaw( newState );
      decide( newState, dt );
    }
    m_blocks.clear();
    m_status.m_cutting = m_action == Action::Charge ||
                         m_action == Action::Overhead ||
                         m_action == Action::Swing;
    m_status.m_motorRunning = m_status.m_hasSaw && m_status.m_equipped &&
                              m_action != Action::Draw && m_status.m_health;
    if ( m_status.m_health )
      move( newState, worldDirection( m_input, m_input.m_movement ), dt );
    ModelEntity::update( seconds, level, oldState, newState );
    if ( const auto& overlay = newState.animation().m_overlay )
      m_phase =
          overlay->m_timeSeconds / animationDuration( overlay->m_clipIndex );
    else if ( m_status.m_health )
      m_action = Action::Free;
    if ( m_weapon )
      blade( newState );
  }

  auto Player::onTrigger( const std::vector< TriggerMessage >& messages,
                          TriggerState newState ) -> void
  {
    const auto process = [ & ]( std::span< const TriggerMessage > contacts,
                                bool weapon ) -> void
    {
      for ( const auto& hit : contacts )
      {
        if ( !m_status.m_health )
          break;
        if ( hit.m_type == TriggerType::Signal )
        {
          const auto& context = m_contexts.getContext( hit.m_contextId );
          if ( std::holds_alternative< PickUpWeapon >( context ) )
          {
            m_pickup = hit.m_sourceId;
            m_feedback.push_back(
                { .m_effect = Effect::PickUp, .m_actor = id() } );
          }
          else if ( const auto* reward = std::get_if< Reward >( &context ) )
          {
            m_status.m_gore += reward->m_gore;
            m_feedback.push_back( { .m_effect = reward->m_recovered
                                                    ? Effect::Recover
                                                    : Effect::Rewarded,
                                    .m_position = reward->m_origin,
                                    .m_amount = reward->m_gore,
                                    .m_actor = id() } );
          }
          continue;
        }
        if ( weapon && ( !m_weapon || hit.m_targetId != m_weapon->id() ||
                         m_guardTime < guardRaise ) )
          continue;
        // The guard can intercept an attack before it reaches the body.
        // A missed parry must leave the body's contact eligible.
        const Attack* attack = nullptr;
        if ( !weapon )
          attack = receiveAttack( m_contexts, hit, newState );
        else if ( hit.m_contextId &&
                  sourceHas( hit, CollisionShapeAttribute::Hitbox ) )
          attack = std::get_if< Attack >(
              &m_contexts.getContext( hit.m_contextId ) );
        if ( !attack )
          continue;
        if ( ( m_action == Action::Roll && m_phase < .6F ) ||
             ( m_action == Action::Backstep && m_phase < .5F ) )
          continue;
        const auto cost = .0075F * static_cast< float >( attack->m_damage );
        auto incoming = attack->m_direction;
        incoming.y = 0.F;
        const bool guarding =
            m_guardTime >= guardRaise &&
            glm::dot( newState.m_transform.m_rotation * forward, incoming ) <
                -.5F * glm::length( incoming );
        const bool blocked = guarding && m_status.m_stamina >= cost;
        if ( weapon &&
             ( !blocked || !m_contexts.claimTarget( hit.m_contextId, id() ) ) )
          continue;
        if ( guarding )
        {
          m_regenDelay = .65F;
          m_status.m_stamina = std::max( 0.F, m_status.m_stamina - cost );
          if ( !blocked )
            m_guardTime = 0.F;
        }
        const auto impulse =
            attack->m_direction * attack->m_impulse * ( blocked ? .75F : 1.F );
        if ( blocked )
        {
          m_blocks.push_back(
              { .m_attacker =
                    attack->m_attacker ? attack->m_attacker : hit.m_sourceId,
                .m_reply = Deflected{ .m_impulse = -impulse } } );
          m_feedback.push_back( { .m_effect = Effect::Block,
                                  .m_position = hit.m_point,
                                  .m_actor = id() } );
        }
        else
        {
          m_status.m_health =
              std::max( 0, m_status.m_health - attack->m_damage );
          m_feedback.push_back( { .m_effect = Effect::Wound,
                                  .m_position = hit.m_point,
                                  .m_actor = id() } );
        }
        horizontal( newState.m_physics, {} );
        applyImpulse( newState.m_physics, impulse );
        m_recoil = .16F;
      }
    };
    // A successful guard claims the attack for the player, even when both
    // the weapon and the body were struck. Other attack contexts remain live.
    process( newState.m_childContacts, true );
    process( messages, false );
  }
}  // namespace chaingore
