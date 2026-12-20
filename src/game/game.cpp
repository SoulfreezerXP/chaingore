#include "game/game.h"

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <utility>

#include "engine/camera.h"
#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/level.h"
#include "engine/model_creator.h"
#include "engine/model_entity.h"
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
    camera->setProjection( engine::Projection::Orthographic );

    // Terrain
    constexpr int tileCount{ 100 };
    constexpr glm::vec3 tileDimensions{ 1.0F, 0.1F, 1.0F };
    const auto terrainMaterial = engine.loadMaterial( "terrain" );
    const auto& tileModel = engine.createModel(
        "terrain_tile", engine::ModelShape::Box, tileDimensions, terrainMaterial );

    constexpr float origin = -static_cast< float >( tileCount ) * 0.5F;
    for ( int z = 0; z < tileCount; ++z )
    {
      for ( int x = 0; x < tileCount; ++x )
      {
        auto tile = std::make_unique< engine::ModelEntity >( tileModel );
        tile->setPosition( { origin + static_cast< float >( x ) + 0.5F,
                             -tileDimensions.y * 0.5F,
                             origin + static_cast< float >( z ) + 0.5F } );
        level->add( std::move( tile ) );
      }
    }

    // Player
    auto player =
        std::make_unique< Player >( engine.loadModel( "player_ext" ) );
    player->setWalkSpeed( 4.0F );
    player->setWalkAcceleration( 20.0F );
    player->setMass( 80.0F );
    m_player = player.get();
    level->add( std::move( player ) );

    // Camera tracking
    camera->follow( *m_player, { 10.0F, 10.0F, 10.0F } );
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
