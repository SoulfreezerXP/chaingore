#include "combat.h"

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <span>
#include <utility>
#include <variant>

#include "engine/game/entity_state.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;

  auto standing( const engine::game::Model& model, glm::vec3 feet,
                 std::uint32_t clip, float mass ) -> EntityState
  {
    auto state = ModelEntity::initialState(
        model, AnimationState{ .m_clipIndex = clip } );
    feet.y += model.naturalDimensions().y * .5F;
    state.m_transform.m_position = feet;
    state.m_physics.m_mass = mass;
    state.m_appearance.m_castsShadow = true;
    using enum CollisionShapeAttribute;
    setAllCollisionShapesAttribute( state.m_geometry, Walkable, false );
    setAllCollisionShapesAttribute( state.m_geometry, ReceiveContacts, true );
    setAllCollisionShapesAttribute( state.m_geometry, Hurtbox, true );
    return state;
  }

  auto Strike::finish( TriggerContexts& registry ) -> void
  {
    if ( m_id )
      registry.release( std::exchange( m_id, 0 ) );
  }
  auto Strike::update( TriggerContexts& registry, UpdateState& newState,
                       std::span< const CollisionShapeId > shapes, bool active,
                       const Attack& attack ) -> void
  {
    if ( active && !m_id )
      m_id = registry.registerContext( attack );
    if ( !active )
      finish( registry );
    for ( auto shape : shapes )
    {
      newState.setCollisionShapeAttribute(
          shape, CollisionShapeAttribute::Hitbox, active );
      newState.setCollisionShapeContext( shape, m_id );
    }
  }

  auto receiveAttack( TriggerContexts& registry, const TriggerMessage& contact,
                      const TriggerState& body ) -> const Attack*
  {
    if ( contact.m_type != TriggerType::Contact || !contact.m_contextId ||
         !sourceHas( contact, CollisionShapeAttribute::Hitbox ) ||
         !hasCollisionShapeAttribute( body.m_geometry.m_collisionMesh.at(
                                          contact.m_targetCollisionShapeId ),
                                      CollisionShapeAttribute::Hurtbox ) )
      return nullptr;
    const auto* attack =
        std::get_if< Attack >( &registry.getContext( contact.m_contextId ) );
    return attack && registry.claimTarget( contact.m_contextId,
                                           contact.m_targetId )
               ? attack
               : nullptr;
  }
}  // namespace chaingore
