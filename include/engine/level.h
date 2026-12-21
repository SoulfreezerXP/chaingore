#pragma once

#include <memory>
#include <vector>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class Level
  {
  public:
    auto add( std::unique_ptr< Entity > entity ) -> void;
    auto saveOldStates() -> void;
    auto update( double deltaTime ) -> void;
    auto draw( Renderer& renderer ) const -> void;

  private:
    std::vector< std::unique_ptr< Entity > > m_entities;
  };
}  // namespace engine
