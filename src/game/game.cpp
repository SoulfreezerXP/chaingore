#include "game/game.h"

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <utility>

#include "engine/camera.h"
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
    auto camera = std::make_unique< engine::Camera >();
    camera->setPosition( { 10.0F, 10.0F, 10.0F } );
    camera->setRotation(
        glm::radians( glm::vec3{ 35.26439F, -135.0F, 0.0F } ) );
    camera->setProjection( engine::Projection::Orthographic );
    camera->setOrthographicHeight( 16.0F );
    camera->setFieldOfView( glm::radians( 50.0F ) );

    // Terrain
    // TODO: Compose terrain from native geometry/materials with matching
    // collision.

    // Player
    auto player =
        std::make_unique< Player >( engine.loadModel( "player_ext" ) );
    player->setWalkSpeed( 4.0F );
    player->setWalkAcceleration( 20.0F );
    player->setMass( 80.0F );
    m_player = player.get();
    level->add( std::move( player ) );

    // Camera tracking
    camera->follow( *m_player );
    auto* activeCamera = camera.get();
    level->add( std::move( camera ) );
    level->setActiveCamera( *activeCamera );

    // House
    // TODO: Compose reusable wall/house parts with matching destruction
    // geometry.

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
        m_engine->terminate();
      else if ( event.m_key == engine::Key::ReleaseAll )
        m_playerMovement = glm::vec2{ 0.0F };
      else if ( event.m_key == engine::Key::Left )
        m_playerMovement.x = pressed ? -1.0F : 0.0F;
      else if ( event.m_key == engine::Key::Right )
        m_playerMovement.x = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::Key::Up )
        m_playerMovement.y = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::Key::Down )
        m_playerMovement.y = pressed ? -1.0F : 0.0F;
    }

    // Player
    const auto* camera = m_engine->activeWorld().activeLevel().activeCamera();
    m_player->setWalkDirection(
        camera->screenToGroundDirection( m_playerMovement ) );
  }

  auto Game::draw( engine::Renderer& ) -> void
  {
    // TODO: Submit game-specific UI/overlays; world rendering stays in the
    // engine.
  }

  auto Game::terminate() -> void
  {
    // Player
    m_player = nullptr;
    m_playerMovement = glm::vec2{ 0.0F };

    m_engine = nullptr;
  }
}  // namespace game
