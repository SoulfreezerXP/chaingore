#include "engine/game_ext/entity.h"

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

  auto UpdateState::registerSpatialChange() -> void
  {
    m_state.m_dirty = true;
    m_level.addEntityForLevelRegistryUpdate( m_index );
  }

  auto UpdateState::animation() const -> const AnimationState&
  {
    return requireAnimation( m_state );
  }

  auto UpdateState::setPosition( glm::vec3 position ) -> void
  {
    if ( m_state.m_transform.m_position != position )
      registerSpatialChange();
    m_state.m_transform.m_position = position;
  }

  auto UpdateState::setRotation( glm::quat rotation ) -> void
  {
    if ( m_state.m_transform.m_rotation != rotation )
      registerSpatialChange();
    m_state.m_transform.m_rotation = rotation;
  }

  auto UpdateState::setScale( glm::vec3 scale ) -> void
  {
    if ( m_state.m_transform.m_scale != scale )
      registerSpatialChange();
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
      registerSpatialChange();
    m_state.m_geometry.m_dimensions = dimensions;
  }

  auto UpdateState::setGeometry( GeometryState geometry ) -> void
  {
    if ( m_state.m_geometry.m_dimensions != geometry.m_dimensions ||
         m_state.m_geometry.m_collisionMesh != geometry.m_collisionMesh )
      registerSpatialChange();
    // A replacement can also change an attachment without moving its shapes.
    m_state.m_dirty = true;
    m_state.m_geometry = std::move( geometry );
  }

  auto UpdateState::setCollisionMesh( std::vector< CollisionShape > shapes )
      -> void
  {
    if ( m_state.m_geometry.m_collisionMesh != shapes )
      registerSpatialChange();
    m_state.m_geometry.m_collisionMesh = std::move( shapes );
  }

  auto UpdateState::setCollisionShape( std::size_t index, CollisionShape shape )
      -> void
  {
    auto& current = m_state.m_geometry.m_collisionMesh.at( index );
    if ( current != shape )
      registerSpatialChange();
    current = shape;
  }

  auto UpdateState::setVisible( bool visible ) -> void
  {
    if ( m_state.m_appearance.m_visible != visible )
      m_state.m_dirty = true;
    m_state.m_appearance.m_visible = visible;
  }

  auto UpdateState::setOpacity( float opacity ) -> void
  {
    if ( m_state.m_appearance.m_opacity != opacity )
      m_state.m_dirty = true;
    m_state.m_appearance.m_opacity = opacity;
  }

  auto UpdateState::setUpdatePolicy( UpdatePolicy policy ) -> void
  {
    if ( m_state.m_updatePolicy != policy )
      m_state.m_dirty = true;
    m_state.m_updatePolicy = policy;
  }

  auto UpdateState::setAnimationTime( float seconds ) -> void
  {
    auto& time = requireAnimation( m_state ).m_timeSeconds;
    if ( time != seconds )
      registerSpatialChange();
    time = seconds;
  }

  auto UpdateState::setAnimationRepeat( bool repeat ) -> void
  {
    auto& current = requireAnimation( m_state ).m_repeat;
    if ( current != repeat )
      m_state.m_dirty = true;
    current = repeat;
  }

  auto UpdateState::setAttachmentSpeed( std::size_t index, float speed ) -> void
  {
    auto& attachment = m_state.m_geometry.m_attachments.at( index );
    auto& current = requireAnimation( attachment ).m_speed;
    if ( current != speed )
      m_state.m_dirty = true;
    current = speed;
  }

  auto UpdateState::clearOverlay() -> void
  {
    auto& overlay = requireAnimation( m_state ).m_overlay;
    if ( overlay )
      registerSpatialChange();
    overlay.reset();
  }

  auto UpdateState::clearAnimation() -> void
  {
    if ( m_state.m_animation )
      registerSpatialChange();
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
      newState.registerSpatialChange();
    setCollisionShapeAttribute( newState.m_state, id, attribute, value );
  }

  auto Entity::setCollisionShapeContext( UpdateState& newState,
                                         CollisionShapeId id,
                                         TriggerContextId context ) -> void
  {
    if ( newState.geometry().m_collisionMesh.at( id ).m_contextId != context )
      newState.registerSpatialChange();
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
