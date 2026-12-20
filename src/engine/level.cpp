#include "engine/level.h"

#include <memory>
#include <utility>

#include "engine/entity.h"

namespace engine
{
  auto Level::add( std::unique_ptr< Entity > entity ) -> void
  {
    m_entities.push_back( std::move( entity ) );
  }

  auto Level::setActiveCamera( Camera& ) -> void
  {
    // TODO: Track the active camera without leaving dangling references on removal.
  }

  auto Level::update( double deltaTime ) -> void
  {
    for ( const auto& entity : m_entities )
    {
      entity->update( deltaTime );
    }
  }

  auto Level::draw( Renderer& ) const -> void
  {
    // TODO: Submit visible entities and the active camera; culling must not discard tick history.
  }
}  // namespace engine
