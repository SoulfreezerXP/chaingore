#pragma once

#include <memory>
#include <span>
#include <vector>

#include "engine/ActionQueue.h"
#include "engine/EventQueue.h"
#include "engine/GameObject.h"
#include "engine/InputProcessor.h"
#include "engine/RenderQueue.h"
#include "engine/Renderer.h"

namespace engine
{
class GameInterface;

class Engine
{
public:
  explicit Engine( std::unique_ptr<Renderer> renderer );
  auto run( GameInterface& game ) -> void;
  auto terminate() -> void;
  auto setPaused( bool paused ) -> void;
  auto setViewport( int width, int height ) -> void
  {
    m_renderQueue.setViewport( width, height );
  }
  [[nodiscard]] auto aspectRatio() const -> float
  {
    return m_renderQueue.aspectRatio();
  }
  struct FrameResult
  {
    bool running;
    int ticks;
    double discardedMs{};
  };
  auto loop( double time ) -> FrameResult;
  auto addGameObject( std::unique_ptr<GameObject> object ) -> void;
  auto addCommand( Command command ) -> void;
  auto prepareResources( std::span<const FrameID> frameIds ) -> bool;

private:
  auto shutdown() -> void;

  std::unique_ptr<Renderer> m_renderer;
  GameInterface* m_game{};
  InputQueue m_inputQueue;
  InputProcessor m_inputProcessor;
  EventQueue m_eventQueue;
  ActionQueue m_actionQueue;
  RenderQueue m_renderQueue;
  std::vector<std::unique_ptr<GameObject>> m_gameObjects;
  bool m_terminationRequested{};
  bool m_paused{};
  double m_previousTime{ -1.0 };
  double m_accumulator{};
};
}  // namespace engine
