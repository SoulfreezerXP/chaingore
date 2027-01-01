#include "breakable.h"

#include <memory>
#include <utility>
#include <vector>

#include "combat.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    auto vulnerable( EntityState state, Breakable::Kind kind, EntityId fade )
        -> EntityState
    {
      if ( !fade && state.m_physics.m_mass == 0.F &&
           state.m_updatePolicy == UpdatePolicy::Near )
        state.m_updatePolicy = UpdatePolicy::Never;
      if ( kind == Breakable::Kind::Foliage )
        setAllCollisionShapesAttribute( state.m_geometry,
                                        CollisionShapeAttribute::Solid, false );
      setAllCollisionShapesAttribute(
          state.m_geometry, CollisionShapeAttribute::ReceiveContacts, true );
      setAllCollisionShapesAttribute( state.m_geometry,
                                      CollisionShapeAttribute::Hurtbox, true );
      return state;
    }
  }  // namespace

  Breakable::Breakable( std::shared_ptr< const engine::game::Model > model,
                        EntityState state, Kind kind, TriggerContexts& contexts,
                        Feedback& feedback, EntityId fade )
      : ModelEntity{ std::move( model ),
                     vulnerable( std::move( state ), kind, fade ) },
        m_kind{ kind },
        m_fade{ fade },
        m_contexts{ contexts },
        m_feedback{ feedback }
  {
  }

  auto Breakable::onTrigger( const std::vector< TriggerMessage >& messages,
                             TriggerState newState ) -> void
  {
    for ( const auto& hit : messages )
    {
      if ( m_health <= 0 )
        break;
      if ( m_kind == Kind::Log && newState.m_physics.m_mass > 0.F &&
           hit.m_blocking && hit.m_normal.y > .5F &&
           sourceHas( hit, CollisionShapeAttribute::Walkable ) )
      {
        newState.m_physics = {};
        newState.m_updatePolicy = UpdatePolicy::Never;
        m_feedback.push_back( { .m_effect = Effect::Splinter,
                                .m_position = hit.m_point,
                                .m_amount = 6 } );
      }
      const auto* attack = receiveAttack( m_contexts, hit, newState );
      if ( !attack || attack->m_weapon == Weapon::Hand )
        continue;
      m_health -= attack->m_damage;
      if ( m_health <= 0 && newState.m_updatePolicy == UpdatePolicy::Never )
        newState.m_updatePolicy = UpdatePolicy::Near;
      m_feedback.push_back(
          { .m_effect = m_kind == Kind::Glass     ? Effect::Glass
                        : m_kind == Kind::Metal   ? Effect::Metal
                        : m_kind == Kind::Foliage ? Effect::Leaves
                                                  : Effect::Wood,
            .m_position = hit.m_point,
            .m_amount = m_kind == Kind::Glass ? 18U : 8U } );
    }
  }

  auto Breakable::update( double, const Level& level,
                          const EntityState& oldState, UpdateState& newState )
      -> void
  {
    if ( m_fade )
      newState.setOpacity( level.state( m_fade ).m_appearance.m_opacity );
    if ( m_health > 0 || !oldState.m_appearance.m_visible )
      return;
    if ( m_kind == Kind::Planks || m_kind == Kind::Log )
      m_feedback.push_back( { .m_effect = Effect::Crash,
                              .m_position = oldState.m_transform.m_position,
                              .m_amount = 32 } );
    newState.setVisible( false );
    newState.setCollisionMesh( {} );
    newState.physics() = {};
    newState.setUpdatePolicy( UpdatePolicy::Never );
  }
}  // namespace chaingore
