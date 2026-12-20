#include "engine/level.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/camera.h"
#include "engine/entity.h"

namespace engine
{
  auto Level::add( std::shared_ptr< Entity > entity ) -> void
  {
    if ( !entity )
      throw std::invalid_argument( "Level entity is required" );
    m_entities.push_back( std::move( entity ) );
  }

  auto Level::setActiveCamera( const std::shared_ptr< Camera >& camera ) -> void
  {
    const auto belongsToLevel = std::ranges::any_of(
        m_entities, [&camera]( const auto& entity ) -> bool
        {
          return entity == camera;
        } );

    if ( !belongsToLevel )
      throw std::invalid_argument( "Active camera must belong to the level" );

    m_activeCamera = camera;
  }

  auto Level::activeCamera() const -> std::shared_ptr< const Camera >
  {
    return m_activeCamera.lock();
  }

  auto Level::update( double deltaTime ) -> void
  {
    const auto camera = m_activeCamera.lock();
    for ( const auto& entity : m_entities )
      if ( entity != camera )
        entity->update( deltaTime );

    // Follow the updated target, regardless of entity insertion order.
    if ( camera )
      camera->update( deltaTime );
  }

  auto Level::draw( Renderer& renderer ) const -> void
  {
    // TODO: Supply the active camera's view to the rendering backend.
    const auto camera = m_activeCamera.lock();
    for ( const auto& entity : m_entities )
      if ( entity->isVisible() && entity != camera )
        entity->draw( renderer );
  }
}  // namespace engine
