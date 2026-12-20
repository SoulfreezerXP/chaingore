#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "engine/level.h"

namespace engine
{
  class World
  {
  public:
    auto add( std::unique_ptr< Level > level ) -> void;
    auto activateLevel( std::size_t index ) -> void;
    auto activeLevel() -> Level&;
    auto update( double deltaTime ) -> void;

  private:
    std::vector< std::unique_ptr< Level > > m_levels;
    Level* m_activeLevel{};
  };
}  // namespace engine
