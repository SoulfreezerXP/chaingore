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
  }
}  // namespace engine
