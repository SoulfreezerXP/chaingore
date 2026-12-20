#include "engine/level.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/camera.h"
#include "engine/entity.h"

namespace engine
{
  auto Level::add( std::unique_ptr< Entity > entity ) -> void
  {
    m_entities.push_back( std::move( entity ) );
  }

  auto Level::setActiveCamera( Camera& camera ) -> void
  {
    const auto belongsToLevel = std::ranges::any_of(
        m_entities, [&camera]( const auto& entity ) -> bool
        {
          return entity.get() == &camera;
        } );

    if ( !belongsToLevel )
      throw std::invalid_argument( "Active camera must belong to the level" );

    m_activeCamera = &camera;
  }

  auto Level::activeCamera() const -> const Camera*
  {
    return m_activeCamera;
  }

  auto Level::update( double deltaTime ) -> void
  {
    for ( const auto& entity : m_entities )
      if ( entity.get() != m_activeCamera )
        entity->update( deltaTime );

    // Follow the updated target, regardless of entity insertion order.
    if ( m_activeCamera != nullptr )
      m_activeCamera->update( deltaTime );
  }

  auto Level::draw( Renderer& renderer ) const -> void
  {
    // TODO: Supply the active camera's view to the rendering backend.
    for ( const auto& entity : m_entities )
      if ( entity->isVisible() && entity.get() != m_activeCamera )
        entity->draw( renderer );
  }
}  // namespace engine
