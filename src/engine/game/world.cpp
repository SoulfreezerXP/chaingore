#include "engine/game/world.h"

#include <cstddef>
#include <glm/ext/matrix_float4x4.hpp>
#include <optional>
#include <stdexcept>
#include <utility>

#include "engine/game/level.h"

namespace engine::game
{
  auto World::update( double deltaTime,
                      const std::optional< glm::mat4 >& viewProjection ) -> void
  {
    if ( m_activeLevelIndex )
      activeLevel().update( deltaTime, viewProjection );
  }

  auto World::draw( DrawInterface& renderer,
                    const std::optional< glm::mat4 >& viewProjection ) const
      -> void
  {
    if ( m_activeLevelIndex )
      activeLevel().draw( renderer, viewProjection );
  }

  auto World::add( Level level ) -> void
  {
    m_levels.push_back( std::move( level ) );
  }

  auto World::activateLevel( std::size_t index ) -> void
  {
    if ( index >= m_levels.size() )
      throw std::out_of_range( "Invalid level index" );

    m_activeLevelIndex = index;
  }

  auto World::activeLevel() -> Level&
  {
    if ( !m_activeLevelIndex )
      throw std::logic_error( "No active level" );

    return m_levels.at( *m_activeLevelIndex );
  }

  auto World::activeLevel() const -> const Level&
  {
    if ( !m_activeLevelIndex )
      throw std::logic_error( "No active level" );

    return m_levels.at( *m_activeLevelIndex );
  }
}  // namespace engine::game
