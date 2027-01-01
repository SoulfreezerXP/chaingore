#include "engine/game/entity.h"

#include <cstddef>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/game/draw_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/trigger_message.h"

namespace engine::game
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

  auto UpdateState::setPivot( glm::vec3 pivot ) -> void
  {
    if ( m_state.m_transform.m_pivot != pivot )
      registerSpatialChange();
    m_state.m_transform.m_pivot = pivot;
  }

  auto UpdateState::setLocalRotation( glm::quat rotation ) -> void
  {
    const auto& link = m_level.m_children[ m_index ];
    if ( !link )
      throw std::logic_error( "Local rotation requires an attachment" );
    auto& local = link->m_local;
    if ( local.m_rotation != rotation )
    {
      local.m_rotation = rotation;
      registerSpatialChange();
    }
  }

  auto UpdateState::setPosition( glm::vec3 position ) -> void
  {
    if ( m_level.m_children[ m_index ] )
      throw std::logic_error( "Detach before assigning a world position" );
    if ( m_state.m_transform.m_position != position )
      registerSpatialChange();
    m_state.m_transform.m_position = position;
  }

  auto UpdateState::setRotation( glm::quat rotation ) -> void
  {
    if ( m_level.m_children[ m_index ] )
      throw std::logic_error( "Use setLocalRotation on an attached child" );
    if ( m_state.m_transform.m_rotation != rotation )
      registerSpatialChange();
    m_state.m_transform.m_rotation = rotation;
  }

  auto UpdateState::setScale( glm::vec3 scale ) -> void
  {
    if ( auto& link = m_level.m_children[ m_index ] )
    {
      if ( link->m_local.m_scale != scale )
        registerSpatialChange();
      link->m_local.m_scale = scale;
      return;
    }
    if ( m_state.m_transform.m_scale != scale )
      registerSpatialChange();
    m_state.m_transform.m_scale = scale;
  }

  auto UpdateState::setTransform( const TransformState& transform ) -> void
  {
    setPosition( transform.m_position );
    setRotation( transform.m_rotation );
    setScale( transform.m_scale );
    setPivot( transform.m_pivot );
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

  auto UpdateState::setAnimationSpeed( float speed ) -> void
  {
    auto& current = requireAnimation( m_state ).m_speed;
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

  auto setCollisionShapeAttribute( GeometryState& geometry, std::size_t id,
                                   CollisionShapeAttribute attribute,
                                   bool value ) -> void
  {
    geometry.m_collisionMesh.at( id ).m_attributes.at(
        static_cast< std::size_t >( attribute ) ) = value;
  }

  auto setCollisionShapeContext( GeometryState& geometry, std::size_t id,
                                 TriggerContextId context ) -> void
  {
    geometry.m_collisionMesh.at( id ).m_contextId = context;
  }

  auto setAllCollisionShapesAttribute( GeometryState& geometry,
                                       CollisionShapeAttribute attribute,
                                       bool value ) -> void
  {
    for ( auto& shape : geometry.m_collisionMesh )
      shape.m_attributes.at( static_cast< std::size_t >( attribute ) ) = value;
  }

  auto UpdateState::setCollisionShapeAttribute(
      std::size_t id, CollisionShapeAttribute attribute, bool value ) -> void
  {
    if ( hasCollisionShapeAttribute( geometry().m_collisionMesh.at( id ),
                                     attribute ) != value )
    {
      registerSpatialChange();
      engine::game::setCollisionShapeAttribute( m_state.m_geometry, id,
                                                attribute, value );
    }
  }

  auto UpdateState::setCollisionShapeContext( std::size_t id,
                                              TriggerContextId context ) -> void
  {
    if ( geometry().m_collisionMesh.at( id ).m_contextId != context )
    {
      registerSpatialChange();
      engine::game::setCollisionShapeContext( m_state.m_geometry, id, context );
    }
  }

  auto UpdateState::setAllCollisionShapesAttribute(
      CollisionShapeAttribute attribute, bool value ) -> void
  {
    for ( std::size_t id = 0; id < geometry().m_collisionMesh.size(); ++id )
      setCollisionShapeAttribute( id, attribute, value );
  }

  auto Entity::update( double, const Level&, const EntityState&, UpdateState& )
      -> void
  {
  }

  auto Entity::onTrigger( const std::vector< TriggerMessage >&, TriggerState )
      -> void
  {
  }

  auto Entity::draw( DrawInterface& renderer, const RenderStates& states ) const
      -> void
  {
    renderer.pushDebug( states.m_current, nullptr );
  }
}  // namespace engine::game
