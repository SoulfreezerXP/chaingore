#include "engine/game/entity.h"

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <vector>

#include "engine/game/collidable.h"
#include "engine/game/level.h"
#include "engine/game/trigger.h"

namespace engine::game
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

  auto Entity::updatePolicy() const -> UpdatePolicy
  {
    return m_updatePolicy;
  }

  auto Entity::setUpdatePolicy( UpdatePolicy policy ) -> void
  {
    if ( m_updatePolicy != policy )
    {
      m_updatePolicy = policy;
      updateLevelRegistry();
    }
  }

  auto Entity::castsShadow() const -> bool
  {
    return m_castsShadow;
  }

  auto Entity::setCastsShadow( bool enabled ) -> void
  {
    m_castsShadow = enabled;
  }

  auto Entity::updateLevelRegistry() -> void
  {
    if ( m_level )
      m_level->updateLevelRegistry( *this );
  }

  auto Entity::trigger( Entity& target, TriggerType type ) -> void
  {
    if ( !m_level || target.m_level != m_level )
      throw std::invalid_argument( "Trigger entities must belong to the same level" );

    m_level->queueTrigger( *this, target, type );
  }

  auto Entity::onTrigger( const std::vector< Trigger >& ) -> void
  {
  }

  auto Entity::setPosition( glm::vec3 position ) -> void
  {
    if ( m_position == position )
      return;

    if ( m_level )
    {
      if ( const auto* collidable = dynamic_cast< const Collidable* >( this );
           collidable && !collidable->collisionShapes().empty() )
        position = m_level->resolveMovement( *this, *collidable, position );
    }

    if ( m_position != position )
    {
      m_position = position;
      updateLevelRegistry();
    }
  }

  auto Entity::setRotation( glm::vec3 rotation ) -> void
  {
    if ( m_rotation != rotation )
    {
      m_rotation = rotation;
      updateLevelRegistry();
    }
  }

  auto Entity::setDimensions( glm::vec3 dimensions ) -> void
  {
    if ( m_dimensions != dimensions )
    {
      m_dimensions = dimensions;
      updateLevelRegistry();
    }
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
}  // namespace engine::game
