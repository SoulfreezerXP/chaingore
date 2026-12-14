#pragma once

namespace engine
{
class Engine;
class EventQueue;
class RenderQueue;

class GameInterface
{
public:
  virtual ~GameInterface() = default;
  virtual auto initialize( Engine& engine ) -> void = 0;
  virtual auto update( double deltaTime, EventQueue& eventQueue ) -> void = 0;
  virtual auto draw( RenderQueue& renderQueue ) -> void = 0;
  virtual auto terminate() -> void = 0;
};
}  // namespace engine
