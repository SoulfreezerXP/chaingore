#include "chaingore/chaingore.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <numbers>
#include <numeric>
#include <optional>
#include <utility>

#include "chaingore/chainsaw.h"
#include "chaingore/level_sounds.h"
#include "chaingore/player.h"
#include "district.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/camera.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/entity.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/group_entity.h"
#include "engine/game/level.h"

namespace chaingore
{
  namespace
  {
    constexpr glm::vec3 defaultOffset{ 20.0F, 20.0F, 20.0F };
    constexpr float jogSpeed = 4.4F;
    constexpr float runSpeed = 5.7F;
    constexpr float walkSpeed = 1.9F;
    constexpr float pi = std::numbers::pi_v< float >;
    constexpr float closePitch = 0.23F;

    auto orbitOffset( float yaw, float pitch, float distance ) -> glm::vec3
    {
      const float reach = distance * std::cos( pitch );
      return { reach * std::sin( yaw ), distance * std::sin( pitch ),
               reach * std::cos( yaw ) };
    }
  }

  ChainGore::ChainGore() = default;
  ChainGore::~ChainGore() = default;

  auto ChainGore::initialize( engine::game::EngineToolsInterface& tools )
      -> void
  {
    m_loadingScreen.emplace( tools.assetManager() );
  }

  auto ChainGore::loadNextBatch( engine::game::EngineToolsInterface& tools )
      -> float
  {
    // Count completed CPU batches. The browser decodes effects asynchronously.
    constexpr int setupBatches = 2;  // Level sounds, then player and HUD.
    constexpr int totalBatches = setupBatches + District::batchCount;
    if ( !m_levelSounds )
    {
      m_levelSounds.emplace( tools.assetManager(), tools.soundEngine() );
      m_levelSounds->playMusic();
      return 1.0F / totalBatches;
    }
    if ( !m_player )
    {
      prepareLevel( tools );
      return static_cast< float >( setupBatches ) / totalBatches;
    }
    if ( !m_district )
      return 1.0F;

    const int completed = m_district->buildNext();
    if ( completed == District::batchCount )
      m_district.reset();
    return static_cast< float >( setupBatches + completed ) / totalBatches;
  }

  auto ChainGore::prepareLevel( engine::game::EngineToolsInterface& tools )
      -> void
  {
    auto& assetManager = tools.assetManager();
    m_hud.load( assetManager );

    // Level
    engine::game::Level level;

    // Player: position is the centre; the feet start at ground level.
    auto player =
        std::make_unique< Player >( assetManager.loadModel( "player" ) );
    player->setPosition( { 150.0F, player->naturalDimensions().y * 0.5F, 150.0F } );
    player->setWalkSpeed( jogSpeed );
    player->setWalkAcceleration( 110.0F );
    player->setMass( 80.0F );
    player->setUpdatePolicy( engine::game::UpdatePolicy::Always );

    m_player = player.get();
    level.add( std::move( player ) );

    auto chainsaw =
        std::make_unique< Chainsaw >( assetManager.loadModel( "chainsaw" ) );
    m_chainsaw = chainsaw.get();
    m_player->placeChainsaw( *chainsaw );
    level.add( std::move( chainsaw ) );

    // Follow a point at shoulder height. Turning the player leaves the
    // camera free to orbit while the pivot moves with the player's body.
    auto pivot = std::make_unique< engine::game::GroupEntity >();
    pivot->setPosition( m_player->position() +
                        glm::vec3{ 0.0F, 0.28F * m_player->naturalDimensions().y, 0.0F } );
    m_cameraPivot = pivot.get();
    level.add( std::move( pivot ) );
    m_player->attachChild( *m_cameraPivot );

    // Distinct camera poses keep a lens switch from interpolating between
    // different viewing distances. Only the active camera submits a view.
    using engine::game::Projection;
    const auto addCamera = [ &level, this ]( Projection projection )
        -> engine::game::Camera*
    {
      auto camera = std::make_unique< engine::game::Camera >();
      camera->setProjection( projection );
      camera->setVisible( false );
      camera->follow( *m_player, defaultOffset );
      auto* view = camera.get();
      level.add( std::move( camera ) );
      return view;
    };
    m_orthographicCamera = addCamera( Projection::Orthographic );
    m_perspectiveCamera = addCamera( Projection::Perspective );
    m_telephotoCamera = addCamera( Projection::Telephoto );
    m_thirdPersonCamera = addCamera( Projection::Perspective );
    m_activeCamera = m_perspectiveCamera;
    m_activeCamera->setVisible( true );
    m_closeOrbit = { m_player->rotation().y + pi, closePitch };
    updateCamera( *m_perspectiveCamera, glm::vec2{ 0.0F } );

    m_viewOffset = m_activeCamera->position() - m_player->position();

    // Reuse the same landscape seed on every visit.
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
    m_district = std::make_unique< District >(
        m_world.activeLevel(), assetManager, m_destruction, *m_player,
        m_viewOffset, m_fadeRoofs, 1742U );
  }

  auto ChainGore::updateCamera( engine::game::Camera& selected,
                                glm::vec2 mouseDelta ) -> void
  {
    if ( &selected != m_activeCamera )
    {
      m_activeCamera->setVisible( false );
      m_activeCamera = &selected;
      m_activeCamera->setVisible( true );
    }

    // Mouse deltas already represent travel since the last tick.
    constexpr float sensitivity = 0.0015F;
    if ( m_activeCamera == m_thirdPersonCamera )
    {
      m_closeOrbit.x = std::remainder(
          m_closeOrbit.x - sensitivity * mouseDelta.x, 2.0F * pi );
      m_closeOrbit.y = std::clamp( m_closeOrbit.y + sensitivity * mouseDelta.y,
                                   -0.22F, 1.32F );
      m_activeCamera->follow(
          *m_cameraPivot,
          orbitOffset( m_closeOrbit.x, m_closeOrbit.y, 3.65F ) );
      return;
    }

    const float initialPitch = std::atan2(
        defaultOffset.y, std::hypot( defaultOffset.x, defaultOffset.z ) );
    m_orbit.x = std::remainder( m_orbit.x - sensitivity * mouseDelta.x, 2.0F * pi );
    m_orbit.y = std::clamp( m_orbit.y + sensitivity * mouseDelta.y,
                            0.10F - initialPitch, 1.42F - initialPitch );

    if ( m_activeCamera == m_orthographicCamera && m_orbit == glm::vec2{ 0.0F } )
    {
      m_activeCamera->follow( *m_player, defaultOffset );
      return;
    }

    // Match the orthographic view height at the player for either lens.
    const float distance = m_activeCamera == m_orthographicCamera
        ? std::hypot( defaultOffset.x, defaultOffset.y, defaultOffset.z )
        : m_activeCamera->projectionMatrix( 1.0F )[ 1 ][ 1 ] /
              m_orthographicCamera->projectionMatrix( 1.0F )[ 1 ][ 1 ];
    const float yaw = pi * 0.25F + m_orbit.x;
    const float pitch = initialPitch + m_orbit.y;
    m_activeCamera->follow( *m_player, orbitOffset( yaw, pitch, distance ) );
  }

  auto ChainGore::update( engine::game::EngineToolsInterface& tools,
                          double deltaTime,
                          engine::game::EventReaderInterface& eventReader )
      -> void
  {
    using engine::game::Key;
    engine::game::Event event{};
    const auto viewport = tools.viewportDimensions();
    if ( m_loadingScreen )
    {
      // Discard input from the title screen, including clicks to lock the
      // mouse.
      while ( eventReader.pop( event ) )
        if ( event.m_type == engine::game::EventType::Keyboard &&
             event.m_key == Key::Escape &&
             event.m_action == engine::game::KeyAction::Pressed )
        {
          tools.requestExit();
          return;
        }

      m_loadingScreen->update( viewport, loadNextBatch( tools ), deltaTime );
      if ( !m_loadingScreen->isProgressComplete() )
        return;
      if ( m_loadingScreen->isFinished() )
        m_loadingScreen.reset();
    }

    m_hud.layout( viewport );
    auto* selected = m_activeCamera;
    glm::vec2 mouseDelta{ 0.0F };
    bool resetView = false;

    while ( eventReader.pop( event ) )
    {
      if ( event.m_type == engine::game::EventType::MouseMotion )
      {
        mouseDelta += glm::vec2{ event.m_deltaX, event.m_deltaY };
        continue;
      }

      const bool pressed = event.m_action == engine::game::KeyAction::Pressed;

      if ( event.m_key == Key::Escape && pressed )
      {
        tools.requestExit();

        return;
      }
      else if ( event.m_key == Key::ReleaseAll )
      {
        m_mouseHistory = {};
        m_arrowMovement = glm::vec2{ 0.0F };
        m_forwardHeld = m_backwardHeld = m_leftHeld = m_rightHeld = false;
        mouseDelta = glm::vec2{ 0.0F };
        m_walkHeld = false;
        m_rHeld = m_leftShiftHeld = m_rightShiftHeld = false;
        m_spaceHeld = m_leftMouseHeld = false;
        m_attackQueued = false;
      }
      else if ( event.m_key == Key::H && pressed )
        m_fadeRoofs = !m_fadeRoofs;
      else if ( event.m_key == Key::B && pressed )
        selected = m_perspectiveCamera;
      else if ( event.m_key == Key::T && pressed )
        selected = m_telephotoCamera;
      else if ( event.m_key == Key::G && pressed && m_player && selected != m_thirdPersonCamera )
      {
        selected = m_thirdPersonCamera;
        m_closeOrbit = { m_player->rotation().y + pi, closePitch };
        mouseDelta = glm::vec2{ 0.0F };
        resetView = true;
      }
      else if ( event.m_key == Key::N && pressed && selected != m_orthographicCamera )
      {
        selected = m_orthographicCamera;
        m_orbit = glm::vec2{ 0.0F };
        mouseDelta = glm::vec2{ 0.0F };
        resetView = true;
      }
      else if ( event.m_key == Key::W )
        m_forwardHeld = pressed;
      else if ( event.m_key == Key::S )
        m_backwardHeld = pressed;
      else if ( event.m_key == Key::A )
        m_leftHeld = pressed;
      else if ( event.m_key == Key::D )
        m_rightHeld = pressed;
      else if ( event.m_key == Key::Space || event.m_key == Key::MouseLeft )
      {
        if ( event.m_key == Key::Space )
          m_spaceHeld = pressed;
        else
          m_leftMouseHeld = pressed;
        if ( pressed )
          m_attackQueued = true;
      }
      else if ( event.m_key == Key::V )
        m_walkHeld = pressed;
      else if ( event.m_key == Key::R )
        m_rHeld = pressed;
      else if ( event.m_key == Key::ShiftLeft )
        m_leftShiftHeld = pressed;
      else if ( event.m_key == Key::ShiftRight )
        m_rightShiftHeld = pressed;
      else if ( event.m_key == Key::Q && pressed && m_chainsaw &&
                m_player && !m_player->isSwinging() )
        m_chainsaw->toggleExtension();
      else if ( event.m_key == Key::E && pressed && m_player )
      {
        m_attackQueued = false;
        m_player->toggleChainsaw();
      }
      else if ( event.m_key == Key::Left )
        m_arrowMovement.x = pressed ? -1.0F : 0.0F;
      else if ( event.m_key == Key::Right )
        m_arrowMovement.x = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == Key::Up )
        m_arrowMovement.y = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == Key::Down )
        m_arrowMovement.y = pressed ? -1.0F : 0.0F;
    }

    // Player
    if ( m_player && m_activeCamera )
    {
      // Mouse events arrive in display-sized batches. Share each delta across
      // five simulation ticks, preserving total travel even after input stops.
      if ( resetView )
        m_mouseHistory = {};
      std::ranges::rotate( m_mouseHistory, m_mouseHistory.end() - 1 );
      m_mouseHistory.front() = mouseDelta;
      mouseDelta = std::accumulate( m_mouseHistory.begin(), m_mouseHistory.end(),
                                    glm::vec2{ 0.0F } ) /
                   static_cast< float >( m_mouseHistory.size() );

      if ( resetView || selected != m_activeCamera || mouseDelta != glm::vec2{ 0.0F } )
      {
        updateCamera( *selected, mouseDelta );
        // Cameras follow after the player moves. Use the orbit offset so
        // walls can test the new player position in the same tick.
        if ( m_activeCamera == m_orthographicCamera )
          m_viewOffset.reset();
        else
          m_viewOffset = m_activeCamera->position() - m_player->position();
      }

      const glm::vec2 wasd{
          static_cast< float >( m_rightHeld - m_leftHeld ),
          static_cast< float >( m_forwardHeld - m_backwardHeld ) };
      const auto movement = glm::clamp( m_arrowMovement + wasd, -1.0F, 1.0F );
      const bool running = m_leftShiftHeld || m_rightShiftHeld || m_rHeld;
      const auto speed = running ? runSpeed : jogSpeed;
      m_player->setWalkSpeed( m_walkHeld ? walkSpeed : speed );
      if ( m_activeCamera == m_perspectiveCamera || m_activeCamera == m_thirdPersonCamera )
      {
        // Use yaw alone so looking up or down never changes the controls.
        const float yaw = m_activeCamera == m_thirdPersonCamera
                              ? m_closeOrbit.x
                              : pi * 0.25F + m_orbit.x;
        const float c = std::cos( yaw );
        const float s = std::sin( yaw );
        const auto facingYaw =
            m_activeCamera == m_perspectiveCamera
                ? std::optional{ m_activeCamera->rotation().y }
                : std::nullopt;
        m_player->setWalkDirection( { c * movement.x - s * movement.y,
                                      s * movement.x + c * movement.y },
                                    facingYaw );
      }
      else
        m_player->setWalkDirection(
            m_activeCamera->screenToGroundDirection( movement ) );
    }

    // Buffer a single tap through the draw. Holding repeats complete swings.
    if ( m_player && m_chainsaw &&
         ( m_attackQueued || m_spaceHeld || m_leftMouseHeld ) &&
         m_player->trySwing() )
    {
      m_attackQueued = false;
      m_destruction.beginSwing();
      m_levelSounds->playChainsawSwing();
    }

    if ( m_player && m_chainsaw )
      m_chainsaw->updateMotor( deltaTime, *m_player, *m_levelSounds );

    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    m_world.update( deltaTime, m_activeCamera, aspectRatio );
    if ( m_player && m_chainsaw )
    {
      m_player->placeChainsaw( *m_chainsaw );
      if ( m_player->isSwinging() )
      {
        const auto blade = m_chainsaw->blade();
        m_destruction.sweep( blade.m_base, blade.m_tip, m_player->position(),
                             *m_levelSounds );
      }
      // Resolve new hits in the same tick, after tracing the whole sweep.
      m_destruction.advanceBreaks( m_world.activeLevel(), *m_levelSounds,
                                   static_cast< float >( deltaTime ) );
    }
  }

  auto ChainGore::draw( const engine::game::EngineToolsInterface& tools, engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    const auto viewport = tools.viewportDimensions();
    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    if ( !m_loadingScreen || m_loadingScreen->isProgressComplete() )
    {
      m_world.draw( renderer, m_activeCamera, aspectRatio );
      m_hud.draw( renderer );
    }
    if ( m_loadingScreen )
      m_loadingScreen->draw( renderer );
  }

  auto ChainGore::terminate() -> void
  {
    m_district.reset();
    m_loadingScreen.reset();
    m_levelSounds.reset();

    // Player
    m_walkHeld = false;
    m_rHeld = m_leftShiftHeld = m_rightShiftHeld = false;
    m_spaceHeld = m_leftMouseHeld = false;
    m_attackQueued = false;
    m_fadeRoofs = true;
    m_destruction = {};
    m_chainsaw = nullptr;
    m_player = nullptr;
    m_activeCamera = nullptr;
    m_orthographicCamera = m_perspectiveCamera = m_telephotoCamera = nullptr;
    m_thirdPersonCamera = nullptr;
    m_cameraPivot = nullptr;
    m_mouseHistory = {};
    m_orbit = glm::vec2{ 0.0F };
    m_forwardHeld = m_backwardHeld = m_leftHeld = m_rightHeld = false;
    m_arrowMovement = glm::vec2{ 0.0F };
  }
}  // namespace chaingore
