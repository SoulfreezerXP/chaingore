#include "enemy.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <utility>
#include <variant>
#include <vector>

#include "combat.h"
#include "engine/game/model.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  using namespace engine::game_ext;

  namespace
  {
    auto spawnState( const engine::game::Model& model, const Patrol& patrol,
                     float mass ) -> EntityState
    {
      auto state = standing( model, patrol.m_home,
                             model.getAnimationIdByName( "Sway" ), mass );
      const auto direction = patrol.m_end - patrol.m_home;
      if ( direction.x != 0.F || direction.z != 0.F )
        state.m_transform.m_rotation = glm::angleAxis(
            std::atan2( direction.x, direction.z ), glm::vec3{ 0, 1, 0 } );
      return state;
    }
  }  // namespace

  Enemy::Enemy( const std::shared_ptr< const engine::game::Model >& model,
                Encounter encounter, Patrol patrol, Behaviour behaviour,
                float mass )
      : ModelEntity{ model, spawnState( *model, patrol, mass ) },
        m_encounter{ encounter },
        m_patrol{ patrol },
        m_behaviour{ behaviour },
        m_health{ behaviour.m_health },
        m_idle{ getAnimationIdByName( "Sway" ) },
        m_walk{ getAnimationIdByName( "Shamble" ) },
        m_fall{ getAnimationIdByName( "Collapse" ) }
  {
  }

  auto Enemy::approach( UpdateState& newState, float ) -> float
  {
    setAnimation( newState, m_walk, m_patrol.m_pace, .12F );
    return m_patrol.m_pace * m_behaviour.m_stride / animationDuration( m_walk );
  }

  auto Enemy::pursue( float dt, const Level& level, const EntityState& oldState,
                      UpdateState& newState ) -> void
  {
    const auto position = oldState.m_transform.m_position;
    auto delta =
        level.state( m_encounter.m_player ).m_transform.m_position - position;
    delta.y = 0.F;
    const auto distance = glm::length( delta );
    m_engaged = distance < m_behaviour.m_range &&
                level.hasLineOfSight( id(), m_encounter.m_player );
    if ( !m_engaged )
    {
      delta = ( m_returning ? m_patrol.m_home : m_patrol.m_end ) - position;
      delta.y = 0.F;
      if ( glm::length( delta ) < .15F )
      {
        m_returning = !m_returning;
        setAnimation( newState, m_idle, 1.F, .12F );
        return;
      }
    }
    const auto length = glm::length( delta );
    constexpr glm::vec3 forward{ 0, 0, 1 };
    const auto facing = oldState.m_transform.m_rotation * forward;
    const auto yaw = std::atan2( facing.x, facing.z );
    const auto angle =
        length > .001F ? std::remainder( std::atan2( delta.x, delta.z ) - yaw,
                                         2.F * std::numbers::pi_v< float > )
                       : 0.F;
    const auto step = std::clamp( angle, -2.35F * dt, 2.35F * dt );
    newState.setRotation( glm::angleAxis( yaw + step, glm::vec3{ 0, 1, 0 } ) );

    const bool inReach = m_engaged && distance <= m_behaviour.m_reach;
    if ( inReach && std::abs( angle - step ) < .075F )
    {
      m_blow = chooseBlow();
      setAnimation( newState, m_blow->m_clip, 1.F, .08F );
      newState.setAnimationRepeat( false );
      return;
    }
    if ( inReach || std::abs( angle ) >= 1.F )
    {
      setAnimation( newState, m_idle, 1.F, .12F );
      return;
    }
    const auto velocity = ( newState.transform().m_rotation * forward ) *
                          approach( newState, length );
    newState.physics().m_velocity.x = velocity.x;
    newState.physics().m_velocity.z = velocity.z;
  }

  auto Enemy::update( double deltaTime, const Level& level,
                      const EntityState& oldState, UpdateState& newState )
      -> void
  {
    if ( !oldState.m_appearance.m_visible )
      return;
    const auto dt = static_cast< float >( deltaTime );
    auto& motion = newState.physics();
    const auto shape = strikingShape( newState );
    if ( m_blow && playback( oldState ).m_timeSeconds >=
                       animationDuration( m_blow->m_clip ) )
    {
      m_rest = m_behaviour.m_rest;
      m_blow.reset();
    }
    newState.setAnimationRepeat( !m_blow );
    if ( m_stagger > 0.F )
    {
      const auto damping = std::exp( -10.F * dt );
      motion.m_velocity.x *= damping;
      motion.m_velocity.z *= damping;
      m_stagger -= dt;
    }
    else
    {
      motion.m_velocity.x = motion.m_velocity.z = 0.F;
    }
    if ( !m_health )
    {
      if ( m_killer )
        m_encounter.m_contexts.send(
            level, std::exchange( m_killer, 0 ),
            Reward{ .m_gore = m_behaviour.m_reward,
                    .m_origin = oldState.m_transform.m_position } );
      m_blow.reset();
      m_engaged = false;
      setAnimation( newState, m_fall, 1.F, .06F );
      newState.setAnimationRepeat( false );
      // The collapse clip is authored relative to the standing origin.
      motion = {};
      Entity::setAllCollisionShapesAttribute(
          newState, CollisionShapeAttribute::Solid, false );
      Entity::setAllCollisionShapesAttribute(
          newState, CollisionShapeAttribute::ReceiveContacts, false );
      Entity::setAllCollisionShapesAttribute(
          newState, CollisionShapeAttribute::Hurtbox, false );
      if ( playback( oldState ).m_clipIndex == m_fall &&
           playback( oldState ).m_timeSeconds >= animationDuration( m_fall ) )
        newState.appearance().m_opacity =
            std::max( 0.F, oldState.m_appearance.m_opacity - dt );
      if ( newState.appearance().m_opacity <= 0.F )
      {
        newState.appearance().m_visible = false;
        newState.setGeometry( {} );
        newState.clearAnimation();
        return;
      }
    }
    else if ( !m_blow )
    {
      if ( m_rest > 0.F || m_stagger > 0.F )
      {
        m_rest = std::max( 0.F, m_rest - dt );
        setAnimation( newState, m_idle, 1.F, .1F );
      }
      else
        pursue( dt, level, oldState, newState );
    }
    ModelEntity::update( deltaTime, level, oldState, newState );
    const auto phase = m_blow ? newState.animation().m_timeSeconds /
                                    animationDuration( m_blow->m_clip )
                              : 0.F;
    const bool active =
        m_blow && phase >= m_blow->m_open && phase <= m_blow->m_close;
    const auto forward = newState.transform().m_rotation * glm::vec3{ 0, 0, 1 };
    const auto attack = active ? Attack{ .m_weapon = m_blow->m_weapon,
                                         .m_damage = m_blow->m_damage,
                                         .m_impulse = m_blow->m_impulse,
                                         .m_direction = forward }
                               : Attack{};
    m_strike.update( m_encounter.m_contexts, newState, { shape }, active,
                     attack );
  }

  auto Enemy::onTrigger( const std::vector< TriggerMessage >& messages,
                         TriggerState newState ) -> void
  {
    for ( const auto& hit : messages )
    {
      if ( !m_health )
        break;
      if ( hit.m_type == TriggerType::Signal )
      {
        const auto& context =
            m_encounter.m_contexts.getContext( hit.m_contextId );
        if ( const auto* block = std::get_if< Deflected >( &context ) )
        {
          applyImpulse( newState.m_physics, block->m_impulse );
          m_blow.reset();
          m_stagger = .34F;
        }
        continue;
      }
      using enum CollisionShapeAttribute;
      if ( m_blow && m_blow->m_groundImpact && hit.m_normal.y > .5F &&
           sourceHas( hit, Solid ) && sourceHas( hit, Walkable ) &&
           hasCollisionShapeAttribute( newState.m_geometry.m_collisionMesh.at(
                                           hit.m_targetCollisionShapeId ),
                                       Hitbox ) )
      {
        m_blow->m_groundImpact = false;
        m_encounter.m_feedback.push_back(
            { .m_effect = Effect::GroundImpact, .m_position = hit.m_point } );
      }
      const auto* attack =
          receiveAttack( m_encounter.m_contexts, hit, newState );
      if ( !attack )
        continue;
      m_health = std::max( 0, m_health - attack->m_damage );
      applyImpulse( newState.m_physics,
                    attack->m_direction * attack->m_impulse );
      m_stagger = .16F;
      m_encounter.m_feedback.push_back(
          { .m_effect = m_health ? Effect::Flesh : Effect::Kill,
            .m_position = hit.m_point } );
      if ( !m_health )
        m_killer = hit.m_sourceId;
    }
  }
}  // namespace chaingore
