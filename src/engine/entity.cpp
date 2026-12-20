#include "engine/entity.h"

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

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
      {
        return false;
      }
    }

    return true;
  }

  auto Entity::setPosition( glm::vec3 position ) -> void
  {
    m_position = position;
  }

  auto Entity::setRotation( glm::vec3 rotation ) -> void
  {
    m_rotation = rotation;
  }

  auto Entity::setDimensions( glm::vec3 dimensions ) -> void
  {
    m_dimensions = dimensions;
  }

  auto Entity::setVisible( bool visible ) -> void
  {
    m_visible = visible;
  }

  Entity::~Entity()
  {
    detachFromParent();

    if ( m_children )
    {
      for ( auto* child : *m_children )
      {
        child->m_parent = nullptr;
      }
    }
  }

  auto Entity::attachChild( Entity& child ) -> void
  {
    if ( child.m_parent == this )
    {
      return;
    }

    for ( const auto* ancestor = this; ancestor != nullptr;
          ancestor = ancestor->m_parent )
    {
      if ( ancestor == &child )
      {
        return;
      }
    }

    if ( !m_children )
    {
      m_children = std::make_unique< std::vector< Entity* > >();
    }
    m_children->push_back( &child );

    child.detachFromParent();
    child.m_parent = this;
  }

  auto Entity::detachChild( Entity& child ) -> void
  {
    if ( child.m_parent != this )
    {
      return;
    }

    std::erase( *m_children, &child );
    child.m_parent = nullptr;

    if ( m_children->empty() )
    {
      m_children.reset();
    }
  }

  auto Entity::detachFromParent() -> void
  {
    if ( m_parent != nullptr )
    {
      m_parent->detachChild( *this );
    }
  }
}  // namespace engine
