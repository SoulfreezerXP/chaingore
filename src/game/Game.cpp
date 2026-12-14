#include "game/Game.h"

#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/RenderQueue.h"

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
    if ( event == engine::Event::Escape )
    {
      m_engine->terminate();
    }
  }
}

auto Game::draw( engine::RenderQueue& ) -> void
{
}

auto Game::terminate() -> void
{
  m_engine = nullptr;
}
}  // namespace game
