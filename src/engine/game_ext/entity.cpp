#include "engine/game_ext/entity.h"

#include <cstddef>
#include <utility>
#include <vector>

#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/scene_renderer.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game_ext
{
  namespace
  {
    auto nextEntityId() -> EntityId
    {
      static EntityId nextId{ 1 };
      return nextId++;
    }
  }  // namespace

  Entity::Entity( EntityState initial )
      : m_id{ nextEntityId() }, m_states{ initial, std::move( initial ) }
  {
  }

  auto Entity::setCollisionShapeAttribute( EntityState& state,
                                           CollisionShapeId id,
                                           CollisionShapeAttribute attribute,
                                           bool value ) -> void
  {
    auto& shape = state.m_geometry.m_collisionMesh.at( id );
    shape.m_attributes.at( static_cast< std::size_t >( attribute ) ) = value;
  }

  auto Entity::setAllCollisionShapesAttribute(
      EntityState& state, CollisionShapeAttribute attribute, bool value )
      -> void
  {
    for ( auto& shape : state.m_geometry.m_collisionMesh )
      shape.m_attributes.at( static_cast< std::size_t >( attribute ) ) = value;
  }

  auto Entity::update( double, const Level&, const EntityState&, EntityState& )
      -> void
  {
  }

  auto Entity::onTrigger( const std::vector< TriggerMessage >&, TriggerState )
      -> void
  {
  }

  auto Entity::draw( SceneRenderer& renderer, const RenderStates& states ) const
      -> void
  {
    renderer.submitDebug( states.m_current, nullptr );
  }
}  // namespace engine::game_ext
