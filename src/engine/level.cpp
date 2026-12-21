#include "engine/level.h"

#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/camera.h"
#include "engine/entity.h"
#include "engine/trigger_event.h"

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

  auto Level::trigger( const Entity& source, Entity& target,
                       TriggerReason reason ) -> void
  {
    if ( source.m_level != this || target.m_level != this )
      throw std::invalid_argument( "Trigger entities must belong to this level" );

    m_triggerQueue.push( source, target, reason );
  }

  auto Level::update( double deltaTime ) -> void
  {
    const auto camera = m_activeCamera.lock();
    // Prototype: update every non-static entity, irrespective of distance.
    const auto entities = m_entities;
    for ( const auto& entity : entities )
      if ( entity != camera && entity->updateMode() != UpdateMode::Static )
        entity->update( deltaTime );

    if ( camera )
      camera->update( deltaTime );

    // All updates are complete. Events emitted by callbacks wait one tick.
    m_triggerQueue.dispatch();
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
