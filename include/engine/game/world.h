#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "engine/game/level.h"

namespace engine::game
{
  class Camera;
  class RenderSubmissionInterface;

  class World
  {
  public:
    auto add( Level level ) -> void;
    auto activateLevel( std::size_t index ) -> void;
    [[nodiscard]] auto activeLevel() -> Level&;
    [[nodiscard]] auto activeLevel() const -> const Level&;
    auto saveOldStates() -> void;
    auto update( double deltaTime, const Camera* camera = nullptr,
                 float aspectRatio = 0.0F ) -> void;
    auto draw( RenderSubmissionInterface& renderer, const Camera* camera = nullptr,
               float aspectRatio = 0.0F ) const -> void;

  private:
    std::vector< Level > m_levels;
    std::optional< std::size_t > m_activeLevelIndex;
  };
}  // namespace engine::game
