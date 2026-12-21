#pragma once

#include <memory>
#include <vector>

#include "engine/entity.h"

namespace engine
{
  class Camera;
  class Renderer;

  class Level
  {
  public:
    auto add( std::unique_ptr< Entity > entity ) -> void;
    auto setActiveCamera( Camera& camera ) -> void;
    [[nodiscard]] auto activeCamera() const -> const Camera*;
    auto update( double deltaTime ) -> void;
    auto draw( Renderer& renderer ) const -> void;

  private:
    std::vector< std::unique_ptr< Entity > > m_entities;
    // Non-owning pointer to a camera in m_entities.
    Camera* m_activeCamera{};
  };
}  // namespace engine
