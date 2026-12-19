#include "game/game.h"

#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/game_interface.h"

namespace game
{
  auto Game::initialize( engine::Engine& engine ) -> void
  {
    m_engine = &engine;
  }

  auto Game::update( double, engine::EventQueue& eventQueue ) -> void
  {
    engine::Event event{};
    while ( eventQueue.pop( event ) )
    {
      if ( event.m_key == engine::Key::Escape &&
           event.m_action == engine::KeyAction::Pressed )
      {
        m_engine->terminate();
      }
    }
  }

  auto Game::draw( engine::Renderer& ) -> void
  {
  }

  auto Game::terminate() -> void
  {
    m_engine = nullptr;
  }
}  // namespace game
