#include "engine/game_ext/entity.h"

#include <algorithm>
#include <cstddef>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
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
    auto sameShape( const CollisionShape& a, const CollisionShape& b ) -> bool
    {
      return a.m_position == b.m_position && a.m_rotation == b.m_rotation &&
             a.m_dimensions == b.m_dimensions &&
             a.m_rotateWithEntity == b.m_rotateWithEntity &&
             a.m_templateIndex == b.m_templateIndex &&
             a.m_contextId == b.m_contextId && a.m_attributes == b.m_attributes;
    }

    auto requireAnimation( auto& state ) -> auto&
    {
      if ( !state.m_animation )
        throw std::logic_error( "Missing animation" );
      return *state.m_animation;
    }
  }  // namespace

  UpdateState::UpdateState( EntityState& state, Level& level,
                            std::size_t index )
      : m_state{ state }, m_level{ level }, m_index{ index }
  {
  }

  auto UpdateState::registerChange() -> void
  {
    m_level.addEntityForLevelRegistryUpdate( m_index );
  }

  auto UpdateState::animation() const -> const AnimationState&
  {
    return requireAnimation( m_state );
  }

  auto UpdateState::setPosition( glm::vec3 position ) -> void
  {
    if ( m_state.m_transform.m_position != position )
      registerChange();
    m_state.m_transform.m_position = position;
  }

  auto UpdateState::setRotation( glm::quat rotation ) -> void
  {
    if ( m_state.m_transform.m_rotation != rotation )
      registerChange();
    m_state.m_transform.m_rotation = rotation;
  }

  auto UpdateState::setScale( glm::vec3 scale ) -> void
  {
    if ( m_state.m_transform.m_scale != scale )
      registerChange();
    m_state.m_transform.m_scale = scale;
  }

  auto UpdateState::setTransform( const TransformState& transform ) -> void
  {
    setPosition( transform.m_position );
    setRotation( transform.m_rotation );
    setScale( transform.m_scale );
  }

  auto UpdateState::setDimensions( glm::vec3 dimensions ) -> void
  {
    if ( m_state.m_geometry.m_dimensions != dimensions )
      registerChange();
    m_state.m_geometry.m_dimensions = dimensions;
  }

  auto UpdateState::setGeometry( GeometryState geometry ) -> void
  {
    if ( m_state.m_geometry.m_dimensions != geometry.m_dimensions ||
         !std::ranges::equal( m_state.m_geometry.m_collisionMesh,
                              geometry.m_collisionMesh, sameShape ) )
      registerChange();
    m_state.m_geometry = std::move( geometry );
  }

  auto UpdateState::setCollisionMesh( std::vector< CollisionShape > shapes )
      -> void
  {
    if ( !std::ranges::equal( m_state.m_geometry.m_collisionMesh, shapes,
                              sameShape ) )
      registerChange();
    m_state.m_geometry.m_collisionMesh = std::move( shapes );
  }

  auto UpdateState::setCollisionShape( std::size_t index, CollisionShape shape )
      -> void
  {
    auto& current = m_state.m_geometry.m_collisionMesh.at( index );
    if ( !sameShape( current, shape ) )
      registerChange();
    current = shape;
  }

  auto UpdateState::setUpdatePolicy( UpdatePolicy policy ) -> void
  {
    m_state.m_updatePolicy = policy;
  }

  auto UpdateState::setAnimationTime( float seconds ) -> void
  {
    auto& time = requireAnimation( m_state ).m_timeSeconds;
    if ( time != seconds )
      registerChange();
    time = seconds;
  }

  auto UpdateState::setAnimationRepeat( bool repeat ) -> void
  {
    requireAnimation( m_state ).m_repeat = repeat;
  }

  auto UpdateState::setAttachmentSpeed( std::size_t index, float speed ) -> void
  {
    requireAnimation( m_state.m_geometry.m_attachments.at( index ) ).m_speed =
        speed;
  }

  auto UpdateState::clearOverlay() -> void
  {
    auto& overlay = requireAnimation( m_state ).m_overlay;
    if ( overlay )
      registerChange();
    overlay.reset();
  }

  auto UpdateState::clearAnimation() -> void
  {
    if ( m_state.m_animation )
      registerChange();
    m_state.m_animation.reset();
  }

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

  auto Entity::setCollisionShapeContext( EntityState& state,
                                         CollisionShapeId id,
                                         TriggerContextId context ) -> void
  {
    state.m_geometry.m_collisionMesh.at( id ).m_contextId = context;
  }

  auto Entity::setAllCollisionShapesAttribute(
      EntityState& state, CollisionShapeAttribute attribute, bool value )
      -> void
  {
    for ( auto& shape : state.m_geometry.m_collisionMesh )
      shape.m_attributes.at( static_cast< std::size_t >( attribute ) ) = value;
  }

  auto Entity::setCollisionShapeAttribute( UpdateState& newState,
                                           CollisionShapeId id,
                                           CollisionShapeAttribute attribute,
                                           bool value ) -> void
  {
    const auto& shape = newState.geometry().m_collisionMesh.at( id );
    if ( hasCollisionShapeAttribute( shape, attribute ) != value )
      newState.registerChange();
    setCollisionShapeAttribute( newState.m_state, id, attribute, value );
  }

  auto Entity::setCollisionShapeContext( UpdateState& newState,
                                         CollisionShapeId id,
                                         TriggerContextId context ) -> void
  {
    if ( newState.geometry().m_collisionMesh.at( id ).m_contextId != context )
      newState.registerChange();
    setCollisionShapeContext( newState.m_state, id, context );
  }

  auto Entity::setAllCollisionShapesAttribute(
      UpdateState& newState, CollisionShapeAttribute attribute, bool value )
      -> void
  {
    for ( CollisionShapeId id = 0;
          id < newState.geometry().m_collisionMesh.size(); ++id )
      setCollisionShapeAttribute( newState, id, attribute, value );
  }

  auto Entity::update( double, const Level&, const EntityState&, UpdateState& )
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
