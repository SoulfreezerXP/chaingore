#pragma once

#include <cstddef>
#include <deque>
#include <optional>

#include "engine/game_ext/level.h"

namespace engine::game_ext
{
  class SceneRenderer;

  class World
  {
  public:
    auto update( double deltaTime ) -> void;
    auto draw( SceneRenderer& renderer ) const -> void;
    auto add( Level level ) -> void;
    auto activateLevel( std::size_t index ) -> void;
    [[nodiscard]] auto activeLevel() -> Level&;
    [[nodiscard]] auto activeLevel() const -> const Level&;

  private:
    // Appending another level preserves references to existing levels.
    std::deque< Level > m_levels;
    std::optional< std::size_t > m_activeLevelIndex;
  };
}  // namespace engine::game_ext
