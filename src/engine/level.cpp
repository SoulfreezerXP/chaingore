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
    // TODO: Track the level's active camera for view and visibility selection.
    // Define lifetime/ownership so camera removal cannot leave a dangling reference.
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
    // TODO: Submit visible entities and the active camera; keep GPU work in Renderer.
    // Preserve stable instance identity and distinguish culling from removal.
  }
}  // namespace engine
