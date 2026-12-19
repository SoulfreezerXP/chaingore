#pragma once

namespace engine
{
  class Entity;
  class Camera;
  class Renderer;

  class Level
  {
  public:
    auto add( Entity& entity ) -> void;
    auto setActiveCamera( Camera& camera ) -> void;
    auto update( double deltaTime ) -> void;
    auto draw( Renderer& renderer ) const -> void;
  };
}  // namespace engine
