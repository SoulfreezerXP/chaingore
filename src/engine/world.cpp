#include "engine/world.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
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
    if ( index >= m_levels.size() )
      throw std::out_of_range( "Invalid level index" );
    m_activeLevelIndex = index;
  }

  auto World::update( double deltaTime ) -> void
  {
    if ( m_activeLevelIndex )
      activeLevel().update( deltaTime );
  }

  auto World::draw( Renderer& renderer ) const -> void
  {
    if ( m_activeLevelIndex )
      m_levels.at( *m_activeLevelIndex )->draw( renderer );
  }

  auto World::activeLevel() -> Level&
  {
    if ( !m_activeLevelIndex )
      throw std::logic_error( "No active level" );
    return *m_levels.at( *m_activeLevelIndex );
  }
}  // namespace engine
