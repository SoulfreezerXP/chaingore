#pragma once

#include <memory>
#include <vector>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  class Level
  {
  public:
    auto add( std::unique_ptr< Entity > entity ) -> void;
    auto saveOldStates() -> void;
    auto update( double deltaTime ) -> void;
    auto draw( RenderSubmissionInterface& renderer ) const -> void;

  private:
    std::vector< std::unique_ptr< Entity > > m_entities;
  };
}  // namespace engine::game
