#pragma once

namespace engine
{
  class Engine;
  class EventQueue;
  class Renderer;

  class GameInterface
  {
  public:
    virtual ~GameInterface() = default;

    virtual auto initialize( Engine& engine ) -> void = 0;
    virtual auto saveOldStates() -> void = 0;
    virtual auto update( Engine& engine, double deltaTime,
                         EventQueue& eventQueue ) -> void = 0;
    virtual auto draw( const Engine& engine, Renderer& renderer ) const
        -> void = 0;
    virtual auto terminate() -> void = 0;
  };
}  // namespace engine
