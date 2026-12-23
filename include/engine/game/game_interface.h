#pragma once

namespace engine::game
{
  class EventReaderInterface;
  class EngineToolsInterface;
  class RenderSubmissionInterface;

  class GameInterface
  {
  public:
    virtual ~GameInterface() = default;

    virtual auto initialize( EngineToolsInterface& tools ) -> void = 0;
    virtual auto saveOldStates() -> void = 0;
    virtual auto update( EngineToolsInterface& tools, double deltaTime,
                         EventReaderInterface& events ) -> void = 0;
    virtual auto draw( const EngineToolsInterface& tools, RenderSubmissionInterface& renderer ) const
        -> void = 0;
    virtual auto terminate() -> void = 0;
  };
}  // namespace engine::game
