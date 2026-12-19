#pragma once

#include "engine/event_queue.h"
#include "engine/input_processor.h"

namespace engine
{
  class GameInterface;
  class World;

  class Engine
  {
  public:
    auto add( World& world ) -> void;
    auto setActiveWorld( World& world ) -> void;
    auto activeWorld() -> World&;

    auto run( GameInterface& game ) -> void;
    auto terminate() -> void;
    auto setPaused( bool paused ) -> void;
  private:
    friend class Platform;

    auto loop( double time ) -> bool;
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
