#include "engine/entity.h"

#include <memory>
#include <vector>

namespace engine
{
  Entity::~Entity()
  {
    if ( m_parent != nullptr )
    {
      m_parent->detach( *this );
    }

    if ( m_children )
    {
      for ( auto* child : *m_children )
      {
        child->m_parent = nullptr;
      }
    }
  }

  auto Entity::attach( Entity& child ) -> void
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
      m_children = std::make_unique<std::vector<Entity*>>();
    }
    m_children->push_back( &child );

    if ( child.m_parent != nullptr )
    {
      child.m_parent->detach( child );
    }
    child.m_parent = this;
  }

  auto Entity::detach( Entity& child ) -> void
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
}  // namespace engine
