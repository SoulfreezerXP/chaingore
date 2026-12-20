#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include "engine/level.h"

namespace engine
{
  class Renderer;

  class World
  {
  public:
    auto add( std::unique_ptr< Level > level ) -> void;
    auto activateLevel( std::size_t index ) -> void;
    auto activeLevel() -> Level&;
    auto update( double deltaTime ) -> void;
    auto draw( Renderer& renderer ) const -> void;

  private:
    std::vector< std::unique_ptr< Level > > m_levels;
    std::optional< std::size_t > m_activeLevelIndex;
  };
}  // namespace engine
