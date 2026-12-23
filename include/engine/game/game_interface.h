#pragma once

namespace engine::game
{
  class EventReader;
  class GameContext;
  class RenderSubmission;

  class GameInterface
  {
  public:
    virtual ~GameInterface() = default;

    virtual auto initialize( GameContext& engine ) -> void = 0;
    virtual auto saveOldStates() -> void = 0;
    virtual auto update( GameContext& engine, double deltaTime,
                         EventReader& events ) -> void = 0;
    virtual auto draw( const GameContext& engine, RenderSubmission& renderer ) const
        -> void = 0;
    virtual auto terminate() -> void = 0;
  };
}  // namespace engine::game
