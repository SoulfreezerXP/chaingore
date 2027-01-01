#include "weapon.h"

#include <algorithm>
#include <cstdint>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <vector>

#include "combat.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_state.h"
#include "engine/game/trigger_message.h"
#include "pickup.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    auto weaponState( const engine::game::Model& model, Weapon kind,
                      glm::vec3 center ) -> EntityState
    {
      std::optional< AnimationState > animation;
      if ( kind == Weapon::Saw )
        animation =
            AnimationState{ .m_clipIndex = model.getAnimationIdByName( "Cut" ),
                            .m_speed = 0.F };
      auto state = ModelEntity::initialState( model, animation );
      // The weapon assets are authored with their origin at the grip.
      auto& pose = state.m_transform;
      pose.m_pivot = -model.localCenter();
      pose.m_rotation =
          glm::angleAxis( std::numbers::pi_v< float >, glm::vec3{ 0, 1, 0 } );
      pose.m_position = center + pose.m_rotation * pose.m_pivot;
      state.m_appearance.m_castsShadow = true;
      for ( auto& shape : state.m_geometry.m_collisionMesh )
        shape.m_attributes = {};
      return state;
    }
  }  // namespace

  WeaponEntity::WeaponEntity(
      const std::shared_ptr< const engine::game::Model >& model, Weapon kind,
      TriggerContexts& contexts, Feedback& feedback, glm::vec3 center,
      const Interaction* interaction )
      : ModelEntity{ model, weaponState( *model, kind, center ) },
        m_kind{ kind },
        m_contexts{ contexts },
        m_feedback{ feedback },
        m_interaction{ interaction }
  {
    if ( kind == Weapon::Saw )
      m_edges = { getCollisionShapeIdByName( "Bar" ),
                  getCollisionShapeIdByName( "Tip" ) };
    else if ( kind == Weapon::Cleaver )
      m_edges = { getCollisionShapeIdByName( "Blade" ) };
    else
      throw std::invalid_argument( "Expected a weapon model" );
  }

  auto WeaponEntity::inReach( const Level& level ) const -> bool
  {
    return !m_carried && m_interaction &&
           chaingore::inReach( level, m_interaction->m_actor, id() );
  }

  auto WeaponEntity::attach( Level& level, EntityId carrier,
                             std::uint32_t bone ) -> void
  {
    if ( m_carried )
      throw std::logic_error( "Weapon is already held" );
    level.addChildToBone( carrier, id(), bone );
    m_carried = true;
    m_falling = false;
  }

  auto WeaponEntity::drop( Level& level ) -> void
  {
    level.detachChild( id() );
    m_carried = false;
    m_falling = true;
    swing( {}, false );
    m_strike.finish( m_contexts );
  }

  auto WeaponEntity::swing( std::optional< Attack > attack, bool running,
                            bool guarding, bool groundImpact ) -> void
  {
    if ( !attack )
      m_impacted = false;
    if ( attack )
      attack->m_weapon = m_kind;
    m_attack = attack;
    m_running = running;
    m_guarding = guarding;
    m_groundImpact = groundImpact;
  }

  auto WeaponEntity::update( double seconds, const Level& level,
                             const EntityState& oldState,
                             UpdateState& newState ) -> void
  {
    if ( !m_carried && m_interaction && m_interaction->m_target == id() )
      m_contexts.send( level, m_interaction->m_actor, PickUpWeapon{} );

    if ( m_falling && oldState.m_physics.m_mass == 0.F )
      newState.physics() = { .m_mass = 1.F };
    else if ( m_carried && oldState.m_physics.m_mass > 0.F )
      newState.physics() = {};
    newState.setAllCollisionShapesAttribute( CollisionShapeAttribute::Solid,
                                             m_falling );
    if ( m_kind == Weapon::Saw )
    {
      const auto speed = newState.animation().m_speed;
      const auto dt = static_cast< float >( seconds );
      newState.setAnimationSpeed(
          m_running
              ? std::min( 1.85F, speed + dt * ( speed < 1.F ? 5.F : .55F ) )
              : std::max( 0.F, speed - dt * 4.5F ) );
    }
    ModelEntity::update( seconds, level, oldState, newState );
    for ( CollisionShapeId shape = 0;
          shape < newState.geometry().m_collisionMesh.size(); ++shape )
      newState.setCollisionShapeAttribute(
          shape, CollisionShapeAttribute::ReceiveContacts,
          m_guarding ||
              ( m_attack && std::ranges::contains( m_edges, shape ) ) );
    m_strike.update( m_contexts, newState, m_edges, m_attack.has_value(),
                     m_attack.value_or( Attack{} ) );
  }

  auto WeaponEntity::onTrigger( const std::vector< TriggerMessage >& messages,
                                TriggerState ) -> void
  {
    if ( !m_attack || m_impacted )
      return;
    for ( const auto& hit : messages )
    {
      if ( hit.m_type != TriggerType::Contact ||
           !sourceHas( hit, CollisionShapeAttribute::Solid ) )
        continue;
      if ( m_groundImpact )
      {
        if ( hit.m_normal.y <= .5F ||
             !sourceHas( hit, CollisionShapeAttribute::Walkable ) )
          continue;
      }
      else if ( m_kind != Weapon::Saw ||
                sourceHas( hit, CollisionShapeAttribute::Hurtbox ) )
        continue;
      m_feedback.push_back(
          { .m_effect = m_groundImpact ? Effect::GroundImpact : Effect::Impact,
            .m_position = hit.m_point,
            .m_actor = m_attack->m_attacker } );
      m_impacted = true;
      break;
    }
  }

  auto WeaponEntity::draw( DrawInterface& renderer,
                           const RenderStates& states ) const -> void
  {
    ModelEntity::draw( renderer, states );
    if ( !m_carried && m_interaction )
    {
      m_beacon = states.m_current.m_transform;
      m_beacon.m_position = worldCenter( m_beacon ) + glm::vec3{ 0, .35F, 0 };
      m_beacon.m_pivot = {};
      const RenderState light{ .m_transform = m_beacon,
                               .m_appearance = states.m_current.m_appearance,
                               .m_geometry = states.m_current.m_geometry,
                               .m_bones = {} };
      renderer.pushLight( { .m_type = LightType::Point,
                            .m_color = { .11F, .86F, 1.F },
                            .m_intensity = 1.65F,
                            .m_radius = 1.65F,
                            .m_considersLightBlocking = false },
                          { .m_previous = light, .m_current = light } );
    }
  }
}  // namespace chaingore
