#pragma once

#include <memory>
#include <unordered_set>
#include <vector>

#include "engine/game/entity.h"

namespace engine::game
{
  class Camera;
  class LevelRegistry;
  class RenderSubmissionInterface;

  class Level
  {
  public:
    Level();
    ~Level();
    Level( const Level& ) = delete;
    auto operator=( const Level& ) -> Level& = delete;
    Level( Level&& other ) noexcept;
    auto operator=( Level&& other ) noexcept -> Level&;

    auto add( std::unique_ptr< Entity > entity ) -> void;
    auto saveOldStates() -> void;
    auto update( double deltaTime, const Camera* camera = nullptr,
                 float aspectRatio = 0.0F ) -> void;
    auto draw( RenderSubmissionInterface& renderer, const Camera* camera = nullptr,
               float aspectRatio = 0.0F ) const -> void;

  private:
    friend class Entity;

    // Refresh registration when an owned entity changes its bounds or policy.
    auto updateLevelRegistry( Entity& entity ) -> void;

    std::vector< std::unique_ptr< Entity > > m_entities;
    std::unique_ptr< LevelRegistry > m_levelRegistry;
    // Entities whose old states must be saved at the beginning of the next tick.
    mutable std::unordered_set< Entity* > m_oldStatesToSave;
  };
}  // namespace engine::game
