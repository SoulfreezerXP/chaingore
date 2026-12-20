#include "game/game.h"

#include "engine/engine.h"
#include "engine/event_queue.h"

namespace game
{
  auto Game::initialize( engine::Engine& engine ) -> void
  {
    m_engine = &engine;

    m_player.setPosition( { 20.0F, 21.0F, 0.0F } );
    m_player.setDimensions( { 0.6F, 0.6F, 1.8F } );
    m_player.setMass( 80.0F );

    m_camera.setPosition( { 20.0F, 11.0F, 12.0F } );
    m_player.attachChild( m_camera );

    m_level.add( m_player );
    m_level.add( m_camera );
    m_level.setActiveCamera( m_camera );

    m_world.add( m_level );
    m_world.setActiveLevel( m_level );

    engine.add( m_world );
    engine.setActiveWorld( m_world );
  }

  auto Game::update( double deltaTime, engine::EventQueue& eventQueue )
      -> void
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

    m_level.update( deltaTime );
  }

  auto Game::draw( engine::Renderer& renderer ) -> void
  {
    m_level.draw( renderer );
  }

  auto Game::terminate() -> void
  {
    m_camera.detachFromParent();
    m_engine = nullptr;
  }
}  // namespace game
