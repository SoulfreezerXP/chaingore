#pragma once

namespace engine
{
  class Terrain;
  class Camera;
  class GameObject;

  class Level
  {
  public:
    auto add( Terrain& terrain ) -> void;
    auto add( Camera& camera ) -> void;
    auto add( GameObject& object ) -> void;
  };
}  // namespace engine
