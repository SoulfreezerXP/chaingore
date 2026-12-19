#pragma once

namespace engine
{
  class Level;

  class World
  {
  public:
    auto add( Level& level ) -> void;
    auto setActiveLevel( Level& level ) -> void;
    auto activeLevel() -> Level&;
  };
}  // namespace engine
