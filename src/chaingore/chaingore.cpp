#include "chaingore/chaingore.h"

#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <utility>

#include "chaingore/player.h"
#include "district.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/camera.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/entity.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/level.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  auto ChainGore::initialize( engine::game::EngineToolsInterface& tools )
      -> void
  {
    auto& assets = tools.assets();

    // Level
    engine::game::Level level;

    // Camera
    auto camera = std::make_unique< engine::game::Camera >();
    camera->setProjection( engine::game::Projection::Orthographic );

    // Player: position is the centre; the feet start at ground level.
    auto player =
        std::make_unique< Player >( assets.loadModel( "player" ) );
    player->setPosition( { 150.0F, player->dimensions().y * 0.5F, 150.0F } );
    player->setWalkSpeed( 1.9F );
    player->setWalkAcceleration( 110.0F );
    player->setMass( 80.0F );
    player->setUpdatePolicy( engine::game::UpdatePolicy::Always );

    // Camera tracking
    camera->follow( *player, { 20.0F, 20.0F, 20.0F } );

    m_player = player.get();
    level.add( std::move( player ) );

    auto saw = std::make_unique< engine::game::ModelEntity >(
        assets.loadModel( "chainsaw" ) );
    saw->setUpdatePolicy( engine::game::UpdatePolicy::Never );
    m_chainsaw = saw.get();
    m_player->placeChainsaw( *saw );
    level.add( std::move( saw ) );

    m_camera = camera.get();
    level.add( std::move( camera ) );

    // Reuse the same landscape seed on every visit.
    District{ level, assets, *m_player, 1742 }.build();

    // World
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
  }

  auto ChainGore::update( engine::game::EngineToolsInterface& tools, double deltaTime,
                     engine::game::EventReaderInterface& eventQueue ) -> void
  {
    engine::game::Event event{};

    while ( eventQueue.pop( event ) )
    {
      const bool pressed = event.m_action == engine::game::KeyAction::Pressed;

      if ( event.m_key == engine::game::Key::Escape && pressed )
      {
        tools.requestExit();

        return;
      }
      else if ( event.m_key == engine::game::Key::ReleaseAll )
        m_playerMovement = glm::vec2{ 0.0F };
      else if ( event.m_key == engine::game::Key::E && pressed && m_player )
        m_player->toggleChainsaw();
      else if ( event.m_key == engine::game::Key::Left )
        m_playerMovement.x = pressed ? -1.0F : 0.0F;
      else if ( event.m_key == engine::game::Key::Right )
        m_playerMovement.x = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::game::Key::Up )
        m_playerMovement.y = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::game::Key::Down )
        m_playerMovement.y = pressed ? -1.0F : 0.0F;
    }

    // Player
    if ( m_player && m_camera )
      m_player->setWalkDirection(
          m_camera->screenToGroundDirection( m_playerMovement ) );

    const auto viewport = tools.viewportDimensions();
    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    m_world.update( deltaTime, m_camera, aspectRatio );
    if ( m_player && m_chainsaw )
      m_player->placeChainsaw( *m_chainsaw );
  }

  auto ChainGore::draw( const engine::game::EngineToolsInterface& tools, engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    const auto viewport = tools.viewportDimensions();
    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    m_world.draw( renderer, m_camera, aspectRatio );
  }

  auto ChainGore::terminate() -> void
  {
    // Player
    m_chainsaw = nullptr;
    m_player = nullptr;
    m_camera = nullptr;
    m_playerMovement = glm::vec2{ 0.0F };
  }
}  // namespace chaingore
