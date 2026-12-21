#include "engine/level.h"

#include <memory>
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

    if ( m_activeCamera )
      m_activeCamera->update( deltaTime );
  }

  auto Level::draw( Renderer& renderer ) const -> void
  {
    // TODO: Supply the active camera's view to the rendering backend.
    for ( const auto& entity : m_entities )
      if ( entity.get() != m_activeCamera && entity->isVisible() )
        entity->draw( renderer );
  }
}  // namespace engine
