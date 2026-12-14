#pragma once

#include "engine/EventQueue.h"
#include "engine/RenderQueue.h"

namespace engine
{
class GameInterface;

class Engine
{
public:
  auto run( GameInterface& game ) -> void;
  auto terminate() -> void;

private:
  auto loop( double time ) -> bool;
  GameInterface* m_game{};
  EventQueue m_eventQueue;
  RenderQueue m_renderQueue;
  bool m_terminationRequested{};
  double m_previousTime{ -1.0 };
  double m_accumulator{};
};
}  // namespace engine
