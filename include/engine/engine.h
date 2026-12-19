#pragma once

#include "engine/event_queue.h"
#include "engine/input_processor.h"

namespace engine
{
  class GameInterface;

  class Engine
  {
  public:
    auto run( GameInterface& game ) -> void;
    auto terminate() -> void;
    auto setPaused( bool paused ) -> void;
    auto loop( double time ) -> bool;

  private:
    auto shutdown() -> void;

    GameInterface* m_game{};
    InputQueue m_inputQueue;
    InputProcessor m_inputProcessor;
    EventQueue m_eventQueue;
    bool m_terminationRequested{};
    bool m_paused{};
    double m_previousTime{ -1.0 };
    double m_accumulator{};
  };
}  // namespace engine
