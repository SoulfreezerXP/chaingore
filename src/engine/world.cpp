#include "engine/world.h"

#include <memory>
#include <utility>

#include "engine/level.h"

namespace engine
{
  auto World::add( std::unique_ptr< Level > level ) -> void
  {
    m_levels.push_back( std::move( level ) );
  }

  auto World::setActiveLevel( Level& level ) -> void
  {
    m_activeLevel = &level;
  }

  auto World::activeLevel() -> Level&
  {
    return *m_activeLevel;
  }
}  // namespace engine
