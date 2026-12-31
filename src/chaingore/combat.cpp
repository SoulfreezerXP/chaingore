#include "combat.h"

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <initializer_list>
#include <utility>
#include <variant>

#include "engine/game/model.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  using namespace engine::game_ext;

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
    Entity::setAllCollisionShapesAttribute( state, Walkable, false );
    Entity::setAllCollisionShapesAttribute( state, ReceiveContacts, true );
    Entity::setAllCollisionShapesAttribute( state, Hurtbox, true );
    return state;
  }

  auto Strike::update( TriggerContextRegistry& registry, UpdateState& newState,
                       std::initializer_list< CollisionShapeId > shapes,
                       bool active, const Attack& attack ) -> void
  {
    if ( active && !m_id )
      m_id = registry.registerContext( attack );
    if ( !active && m_id )
      registry.release( std::exchange( m_id, 0 ) );
    for ( auto shape : shapes )
    {
      Entity::setCollisionShapeAttribute(
          newState, shape, CollisionShapeAttribute::Hitbox, active );
      Entity::setCollisionShapeContext( newState, shape, m_id );
    }
  }

  auto receiveAttack( TriggerContextRegistry& registry,
                      const TriggerMessage& contact, const TriggerState& body )
      -> const Attack*
  {
    if ( contact.m_type != TriggerType::Contact || !contact.m_contextId ||
         !sourceHas( contact, CollisionShapeAttribute::Hitbox ) ||
         !hasCollisionShapeAttribute( body.m_geometry.m_collisionMesh.at(
                                          contact.m_targetCollisionShapeId ),
                                      CollisionShapeAttribute::Hurtbox ) )
      return nullptr;
    const auto* attack =
        std::get_if< Attack >( &registry.getContext( contact.m_contextId ) );
    return attack &&
                   registry.claimHit( contact.m_contextId, contact.m_targetId )
               ? attack
               : nullptr;
  }
}  // namespace chaingore
