#include "engine/level.h"

#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/camera.h"
#include "engine/entity.h"

namespace engine
{
  Level::~Level()
  {
    for ( const auto& entity : m_entities )
      entity->m_level = nullptr;
  }

  auto Level::add( std::shared_ptr< Entity > entity ) -> void
  {
    if ( !entity || entity->m_level )
      throw std::invalid_argument( "Entity must belong to exactly one level" );

    m_entities.push_back( std::move( entity ) );
    auto& added = *m_entities.back();
    added.m_level = this;
  }

  auto Level::setActiveCamera( const std::shared_ptr< Camera >& camera ) -> void
  {
    if ( !camera || camera->m_level != this )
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

    if ( camera )
      camera->update( deltaTime );
  }

  auto Level::draw( Renderer& renderer ) const -> void
  {
    // TODO: Supply the active camera's view to the rendering backend.
    const auto camera = m_activeCamera.lock();
    for ( const auto& entity : m_entities )
      if ( entity != camera && entity->isVisible() )
        entity->draw( renderer );
  }
}  // namespace engine
