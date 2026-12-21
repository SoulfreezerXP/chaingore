#include "engine/level.h"

#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/entity.h"

namespace engine
{
  auto Level::add( std::unique_ptr< Entity > entity ) -> void
  {
    if ( !entity )
      throw std::invalid_argument( "Level requires a non-null entity" );

    m_entities.push_back( std::move( entity ) );
  }

  auto Level::saveOldStates() -> void
  {
    for ( const auto& entity : m_entities )
      entity->saveOldState();
  }

  auto Level::update( double deltaTime ) -> void
  {
    for ( const auto& entity : m_entities )
      entity->update( deltaTime );
  }

  auto Level::draw( Renderer& renderer ) const -> void
  {
    for ( const auto& entity : m_entities )
      if ( entity->isVisible() )
        entity->draw( renderer );
  }
}  // namespace engine
