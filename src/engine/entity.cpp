#include "engine/entity.h"

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <stdexcept>
#include <vector>

#include "engine/level.h"
#include "engine/spatial_bounds.h"
#include "engine/trigger_event.h"

namespace engine
{
  namespace
  {
    auto nextEntityId() -> EntityId
    {
      static EntityId nextId{ 1 };
      return nextId++;
    }
  }  // namespace

  Entity::Entity() : m_id{ nextEntityId() }
  {
  }

  auto Entity::id() const -> EntityId
  {
    return m_id;
  }

  auto Entity::trigger( Entity& target, TriggerReason reason ) const -> void
  {
    if ( !m_level )
      throw std::logic_error( "Trigger source must belong to a level" );

    m_level->trigger( *this, target, reason );
  }

  auto Entity::onTrigger( const std::vector< TriggerEvent >& ) -> void
  {
  }

  auto Entity::position() const -> glm::vec3
  {
    return m_position;
  }

  auto Entity::rotation() const -> glm::vec3
  {
    return m_rotation;
  }

  auto Entity::dimensions() const -> glm::vec3
  {
    return m_dimensions;
  }

  auto Entity::isVisible() const -> bool
  {
    for ( const auto* entity = this; entity != nullptr;
          entity = entity->m_parent )
    {
      if ( !entity->m_visible )
        return false;
    }

    return true;
  }

  auto Entity::updateMode() const -> UpdateMode
  {
    return m_updateMode;
  }

  auto Entity::setUpdateMode( UpdateMode mode ) -> void
  {
    m_updateMode = mode;
    if ( m_level )
      m_level->updateModeChanged( *this );
  }

  auto Entity::visualBounds() const -> SpatialBounds
  {
    const auto half = glm::abs( m_dimensions ) * 0.5F;
    return worldBounds( { .m_minimum = -half, .m_maximum = half } );
  }

  auto Entity::worldBounds( SpatialBounds local ) const -> SpatialBounds
  {
    if ( m_rotation == glm::vec3{} )
      return { .m_minimum = local.m_minimum + m_position,
               .m_maximum = local.m_maximum + m_position };

    // Conservative box enclosing every rotation of the local box.
    const auto radius = glm::length(
        glm::max( glm::abs( local.m_minimum ), glm::abs( local.m_maximum ) ) );
    return { .m_minimum = m_position - glm::vec3{ radius },
             .m_maximum = m_position + glm::vec3{ radius } };
  }

  auto Entity::notifySpatialChange() -> void
  {
    if ( m_level )
      m_level->updateRegistration( *this );
  }

  auto Entity::setPosition( glm::vec3 position ) -> void
  {
    if ( m_position == position )
      return;
    m_position = position;
    notifySpatialChange();
  }

  auto Entity::setRotation( glm::vec3 rotation ) -> void
  {
    if ( m_rotation == rotation )
      return;
    m_rotation = rotation;
    notifySpatialChange();
  }

  auto Entity::setDimensions( glm::vec3 dimensions ) -> void
  {
    if ( m_dimensions == dimensions )
      return;
    m_dimensions = dimensions;
    notifySpatialChange();
  }

  auto Entity::setVisible( bool visible ) -> void
  {
    m_visible = visible;
  }

  auto Entity::velocity() const -> glm::vec3
  {
    return m_velocity;
  }

  auto Entity::acceleration() const -> glm::vec3
  {
    return m_acceleration;
  }

  auto Entity::angularVelocity() const -> glm::vec3
  {
    return m_angularVelocity;
  }

  auto Entity::mass() const -> float
  {
    return m_mass;
  }

  auto Entity::setVelocity( glm::vec3 velocity ) -> void
  {
    m_velocity = velocity;
  }

  auto Entity::setAcceleration( glm::vec3 acceleration ) -> void
  {
    m_acceleration = acceleration;
  }

  auto Entity::setAngularVelocity( glm::vec3 angularVelocity ) -> void
  {
    m_angularVelocity = angularVelocity;
  }

  auto Entity::setMass( float mass ) -> void
  {
    if ( !( mass >= 0.0F ) )
      throw std::invalid_argument( "Mass must be non-negative" );
    m_mass = mass;
  }

  Entity::~Entity()
  {
    detachFromParent();

    if ( m_children )
      for ( auto* child : *m_children ) child->m_parent = nullptr;
  }

  auto Entity::parent() const -> const Entity*
  {
    return m_parent;
  }

  auto Entity::attachChild( Entity& child ) -> void
  {
    if ( child.m_parent == this )
      return;

    for ( const auto* ancestor = this; ancestor != nullptr;
          ancestor = ancestor->m_parent )
    {
      if ( ancestor == &child )
        return;
    }

    if ( !m_children )
      m_children = std::make_unique< std::vector< Entity* > >();
    m_children->push_back( &child );

    child.detachFromParent();
    child.m_parent = this;
  }

  auto Entity::detachChild( Entity& child ) -> void
  {
    if ( child.m_parent != this )
      return;

    std::erase( *m_children, &child );
    child.m_parent = nullptr;

    if ( m_children->empty() )
      m_children.reset();
  }

  auto Entity::detachFromParent() -> void
  {
    if ( m_parent != nullptr )
      m_parent->detachChild( *this );
  }
}  // namespace engine
