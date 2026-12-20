#include "game/game.h"

#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <utility>

#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/level.h"
#include "engine/renderer.h"
#include "engine/world.h"
#include "game/player.h"

namespace game
{
  auto Game::initialize( engine::Engine& engine ) -> void
  {
    m_engine = &engine;

    // Level
    auto level = std::make_unique< engine::Level >();

    // Camera
    // TODO: Configure the level camera for the isometric view and player tracking.

    // Terrain
    // TODO: Compose terrain from native geometry/materials with matching collision.

    // Player
    auto player = std::make_unique< Player >(
        engine.loadModel( "player_ext" ) );
    player->setWalkSpeed( 4.0F );
    player->setWalkAcceleration( 20.0F );
    player->setMass( 80.0F );
    m_player = player.get();
    level->add( std::move( player ) );

    // House
    // TODO: Compose reusable wall/house parts with matching destruction geometry.

    // Tree
    // TODO: Add reusable tree models and their intended destruction behavior.

    // World
    auto world = std::make_unique< engine::World >();
    world->add( std::move( level ) );

    // Engine
    engine.add( std::move( world ) );

    // Activation
    engine.activateWorld( 0 );
    engine.activeWorld().activateLevel( 0 );
  }

  auto Game::update( double, engine::EventQueue& eventQueue ) -> void
  {
    engine::Event event{};

    while ( eventQueue.pop( event ) )
    {
      const bool pressed = event.m_action == engine::KeyAction::Pressed;

      if ( event.m_key == engine::Key::Escape && pressed )
      {
        m_engine->terminate();
      }
      else if ( event.m_key == engine::Key::ReleaseAll )
      {
        m_playerMovement = glm::vec2{ 0.0F };
      }
      else if ( event.m_key == engine::Key::Left )
      {
        m_playerMovement.x = pressed ? -1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Right )
      {
        m_playerMovement.x = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Up )
      {
        m_playerMovement.y = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Down )
      {
        m_playerMovement.y = pressed ? -1.0F : 0.0F;
      }
    }

    // Player
    // TODO: Map screen-relative input to the camera's XZ ground plane.
    m_player->setWalkDirection( m_playerMovement );
  }

  auto Game::draw( engine::Renderer& ) -> void
  {
    // TODO: Submit game-specific UI/overlays; world rendering stays in the engine.
  }

  auto Game::terminate() -> void
  {
    // Player
    m_player = nullptr;
    m_playerMovement = glm::vec2{ 0.0F };

    m_engine = nullptr;
  }
}  // namespace game
