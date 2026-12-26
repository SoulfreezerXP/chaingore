#include "chaingore/chaingore.h"

#include <algorithm>
#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <string_view>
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
#include "engine/game/sound_manager_interface.h"

namespace chaingore
{
  namespace
  {
    constexpr std::string_view idleSound{ "chainsaw-idle-loop" };
    constexpr std::string_view swingSound{ "chainsaw-swing-accent" };
    constexpr float jogSpeed = 4.4F;
    constexpr float runSpeed = 5.7F;
    constexpr float walkSpeed = 1.9F;
  }

  auto ChainGore::initialize( engine::game::EngineToolsInterface& tools )
      -> void
  {
    auto& assets = tools.assets();
    tools.sounds().preload( idleSound );
    tools.sounds().preload( swingSound );
    tools.sounds().playMusic( "abandoned_silences" );

    // Level
    engine::game::Level level;

    // Camera
    auto camera = std::make_unique< engine::game::Camera >();
    camera->setProjection( engine::game::Projection::Orthographic );

    // Player: position is the centre; the feet start at ground level.
    auto player =
        std::make_unique< Player >( assets.loadModel( "player" ) );
    player->setPosition( { 150.0F, player->dimensions().y * 0.5F, 150.0F } );
    player->setWalkSpeed( jogSpeed );
    player->setWalkAcceleration( 110.0F );
    player->setMass( 80.0F );
    player->setUpdatePolicy( engine::game::UpdatePolicy::Always );

    // Camera tracking
    camera->follow( *player, { 20.0F, 20.0F, 20.0F } );

    m_player = player.get();
    level.add( std::move( player ) );

    auto saw = std::make_unique< engine::game::ModelEntity >(
        assets.loadModel( "chainsaw" ) );
    saw->setUpdatePolicy( engine::game::UpdatePolicy::Always );
    saw->setAnimation( "Cut" );
    saw->setAnimationSpeed( 0.0F );
    // The bar grows forward from the housing. Keep the centre fixed at both lengths.
    constexpr float extension = 0.64F;
    auto bounds = saw->dimensions();
    bounds.z += 2.0F * extension;
    saw->setDimensions( bounds );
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
      {
        m_playerMovement = glm::vec2{ 0.0F };
        m_walkHeld = false;
        m_runHeld = false;
        m_attackHeld = false;
        m_attackQueued = false;
      }
      else if ( event.m_key == engine::game::Key::Space )
      {
        m_attackHeld = pressed;
        if ( pressed )
          m_attackQueued = true;
      }
      else if ( event.m_key == engine::game::Key::V )
        m_walkHeld = pressed;
      else if ( event.m_key == engine::game::Key::R )
        m_runHeld = pressed;
      else if ( event.m_key == engine::game::Key::Q && pressed && m_chainsaw &&
                m_player && !m_player->swinging() )
      {
        // Align the links before blending between bar lengths.
        m_chainSpeed = 0.0F;
        m_chainsaw->setAnimationSpeed( 0.0F );
        m_chainsaw->setAnimation( m_extended ? "Extended" : "Standard", 0.0F );
        m_extended = !m_extended;
        m_chainsaw->setAnimation( m_extended ? "Cut_Extended" : "Cut", 0.18F );
      }
      else if ( event.m_key == engine::game::Key::E && pressed && m_player )
      {
        m_attackQueued = false;
        m_player->toggleChainsaw();
      }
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
    {
      const auto speed = m_runHeld ? runSpeed : jogSpeed;
      m_player->setWalkSpeed( m_walkHeld ? walkSpeed : speed );
      m_player->setWalkDirection(
          m_camera->screenToGroundDirection( m_playerMovement ) );
    }

    // Buffer a single tap through the draw. Holding repeats complete swings.
    if ( m_player && m_chainsaw && ( m_attackQueued || m_attackHeld ) &&
         m_player->trySwing() )
    {
      m_attackQueued = false;
      tools.sounds().play( swingSound );
    }

    const bool cutting = m_player && m_player->swinging();
    if ( m_chainsaw && ( cutting || m_chainSpeed > 0.0F ) )
    {
      // The looping clip covers one revolution. Keep its phase across strikes.
      const auto dt = static_cast< float >( deltaTime );
      if ( cutting )
      {
        const float acceleration = m_chainSpeed < 1.0F ? 5.0F : 0.55F;
        m_chainSpeed = std::min( 1.85F, m_chainSpeed + acceleration * dt );
      }
      else
        m_chainSpeed = std::max( 0.0F, m_chainSpeed - 4.5F * dt );
      m_chainsaw->setAnimationSpeed( m_chainSpeed );
    }

    // Free swings add one rev per strike over the continuous idle.
    std::string_view motor;
    if ( cutting || ( m_player && m_player->chainsawReady() ) )
      motor = idleSound;

    if ( motor != m_motorLoop )
    {
      if ( !m_motorLoop.empty() )
        tools.sounds().stopLoop( m_motorLoop );
      if ( !motor.empty() )
        tools.sounds().startLoop( motor );
      m_motorLoop = motor;
    }

    const auto viewport = tools.viewportDimensions();
    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    m_world.update( deltaTime, m_camera, aspectRatio );
    if ( m_player && m_chainsaw )
    {
      m_player->placeChainsaw( *m_chainsaw );
    }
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
    m_walkHeld = false;
    m_runHeld = false;
    m_extended = false;
    m_chainSpeed = 0.0F;
    m_attackHeld = false;
    m_attackQueued = false;
    m_motorLoop = {};
    m_chainsaw = nullptr;
    m_player = nullptr;
    m_camera = nullptr;
    m_playerMovement = glm::vec2{ 0.0F };
  }
}  // namespace chaingore
