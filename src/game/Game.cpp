#include "game/Game.h"

#include <memory>

#include "engine/ActionQueue.h"
#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/RenderQueue.h"
#include "game/objects/player/Player.h"

namespace game
{
auto Game::initialize( engine::Engine& engine ) -> void
{
  m_engine = &engine;
  engine.addGameObject( std::make_unique<Player>() );
  if ( !engine.prepareResources( Player::kFrameIds ) )
  {
    engine.terminate();
  }
}

auto Game::update( double, engine::EventQueue& eventQueue ) -> void
{
  using engine::Key;
  engine::Event event{};
  while ( eventQueue.pop( event ) )
  {
    if ( event.key == Key::Escape && event.pressed )
    {
      m_engine->terminate();
    }
    else if ( event.key == Key::ReleaseAll )
    {
      m_pressedKeys.clear();
    }
    else if ( event.pressed )
    {
      m_pressedKeys.insert( event.key );
    }
    else
    {
      m_pressedKeys.erase( event.key );
    }
  }

  const auto left = m_pressedKeys.contains( Key::Left ) ||
                    m_pressedKeys.contains( Key::A );
  const auto right = m_pressedKeys.contains( Key::Right ) ||
                     m_pressedKeys.contains( Key::D );
  const auto up = m_pressedKeys.contains( Key::Up ) ||
                  m_pressedKeys.contains( Key::W );
  const auto down = m_pressedKeys.contains( Key::Down ) ||
                    m_pressedKeys.contains( Key::S );
  m_engine->addCommand( { .objectId = Player::kId,
                          .action = Player::kMove,
                          .value = { static_cast<double>( right ) -
                                         static_cast<double>( left ),
                                     static_cast<double>( down ) -
                                         static_cast<double>( up ) } } );
}

auto Game::draw( engine::RenderQueue& ) -> void
{
}

auto Game::terminate() -> void
{
  m_pressedKeys.clear();
  m_engine = nullptr;
}
}  // namespace game
