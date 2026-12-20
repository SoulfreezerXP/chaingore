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
    // Level
    auto level = std::make_unique< engine::Level >();

    // Camera
    auto camera = std::make_shared< engine::Camera >();
    camera->setProjection( engine::Projection::Orthographic );

    // Terrain
    constexpr int tileCount{ 100 };
    constexpr glm::vec3 tileDimensions{ 1.0F, 0.1F, 1.0F };
    const auto terrainMaterial = engine.loadMaterial( "terrain" );
    const auto tileModel = engine.createModel(
        "terrain_tile", engine::ModelShape::Box, tileDimensions, terrainMaterial );

    for ( int z = 0; z < tileCount; ++z )
    {
      for ( int x = 0; x < tileCount; ++x )
      {
        auto tile = std::make_unique< engine::ModelEntity >( tileModel );
        tile->setPosition( { ( static_cast< float >( x ) + 0.5F ) * tileDimensions.x,
                             -tileDimensions.y * 0.5F,
                             ( static_cast< float >( z ) + 0.5F ) * tileDimensions.z } );
        level->add( std::move( tile ) );
      }
    }

    // Player
    auto player =
        std::make_shared< Player >( engine.loadModel( "player_ext" ) );
    player->setPosition( { static_cast< float >( tileCount ) * tileDimensions.x * 0.5F,
                           0.0F,
                           static_cast< float >( tileCount ) * tileDimensions.z * 0.5F } );
    player->setWalkSpeed( 4.0F );
    player->setWalkAcceleration( 20.0F );
    player->setMass( 80.0F );
    // Camera tracking
    camera->follow( player, { 10.0F, 10.0F, 10.0F } );
    m_player = player;
    level->add( std::move( player ) );
    level->add( camera );
    level->setActiveCamera( camera );

    // House
    // TODO: Compose reusable wall/house parts with matching destruction
    // geometry.

    // Tree
    // TODO: Add reusable tree models and their intended destruction behavior.

    // World
    auto world = std::make_unique< engine::World >();
    world->add( std::move( level ) );
    world->activateLevel( 0 );

    // Engine
    engine.add( std::move( world ) );

    // Activation
    engine.activateWorld( 0 );
  }

  auto Game::update( engine::Engine& engine, double,
                     engine::EventQueue& eventQueue ) -> void
  {
    engine::Event event{};

    while ( eventQueue.pop( event ) )
    {
      const bool pressed = event.m_action == engine::KeyAction::Pressed;

      if ( event.m_key == engine::Key::Escape && pressed )
        engine.terminate();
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
    if ( const auto player = m_player.lock() )
    {
      const auto camera = engine.activeWorld().activeLevel().activeCamera();
      if ( camera )
        player->setWalkDirection(
            camera->screenToGroundDirection( m_playerMovement ) );
    }
  }

  auto Game::draw( engine::Renderer& ) -> void
  {
    // TODO: Submit game-specific UI/overlays; world rendering stays in the
    // engine.
  }

  auto Game::terminate() -> void
  {
    // Player
    m_player.reset();
    m_playerMovement = glm::vec2{ 0.0F };
  }
}  // namespace game
