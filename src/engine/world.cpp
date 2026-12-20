#include "engine/world.h"

#include <cstddef>
#include <memory>
#include <utility>

#include "engine/level.h"

namespace engine
{
  auto World::add( std::unique_ptr< Level > level ) -> void
  {
    m_levels.push_back( std::move( level ) );
  }

  auto World::activateLevel( std::size_t index ) -> void
  {
    m_activeLevel = m_levels.at( index ).get();
  }

  auto World::update( double deltaTime ) -> void
  {
    if ( m_activeLevel != nullptr )
      m_activeLevel->update( deltaTime );
  }

  auto World::draw( Renderer& renderer ) const -> void
  {
    if ( m_activeLevel != nullptr )
      m_activeLevel->draw( renderer );
  }

  auto World::activeLevel() -> Level&
  {
    return *m_activeLevel;
  }
}  // namespace engine
