#include "game/game.h"

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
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
  namespace
  {
    constexpr glm::vec3 isoCameraOffset{ 10.0F, 10.0F, 10.0F };

    auto isoWalkDirection( glm::vec2 direction ) -> glm::vec2
    {
      const auto forward = glm::normalize( -isoCameraOffset );
      const auto groundForward =
          glm::normalize( glm::vec3{ forward.x, 0.0F, forward.z } );
      const auto right =
          glm::cross( groundForward, glm::vec3{ 0.0F, 1.0F, 0.0F } );

      // Undo the orthographic view's ground-plane foreshortening.
      const auto worldDirection =
          right * direction.x + groundForward * ( direction.y / -forward.y );
      const auto length = glm::length( worldDirection );

      if ( length > 0.0F )
        return { worldDirection.x / length, -worldDirection.z / length };

      return {};
    }
  }  // namespace

  auto Game::initialize( engine::Engine& engine ) -> void
  {
    m_engine = &engine;

    // Level
    auto level = std::make_unique< engine::Level >();

    // Camera
    auto camera = std::make_unique< engine::Camera >();
    camera->setOrthographicHeight( 16.0F );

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
    camera->track( *m_player, isoCameraOffset );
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
    m_player->setWalkDirection( isoWalkDirection( m_playerMovement ) );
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
