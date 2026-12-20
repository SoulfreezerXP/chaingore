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

  auto Level::update( double ) -> void
  {
  }

  auto Level::draw( Renderer& ) const -> void
  {
  }
}  // namespace engine
