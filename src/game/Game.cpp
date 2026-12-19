#include "game/Game.h"

#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/GameInterface.h"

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
    if ( event.key == engine::Key::Escape && event.pressed )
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
