#pragma once

#include <memory>
#include <vector>

#include "engine/level.h"

namespace engine
{
  class World
  {
  public:
    auto add( std::unique_ptr< Level > level ) -> void;
    auto setActiveLevel( Level& level ) -> void;
    auto activeLevel() -> Level&;

  private:
    std::vector< std::unique_ptr< Level > > m_levels;
    Level* m_activeLevel{};
  };
}  // namespace engine
