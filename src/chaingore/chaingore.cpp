#include "chaingore/chaingore.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <numeric>
#include <optional>
#include <utility>

#include "chaingore/chainsaw.h"
#include "chaingore/combat.h"
#include "chaingore/gamepad_controls.h"
#include "chaingore/gore_balance.h"
#include "chaingore/level_sounds.h"
#include "chaingore/player.h"
#include "district.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/camera.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/entity.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/particle_emitter.h"
#include "engine/game/render_submission_interface.h"

namespace chaingore
{
  namespace
  {
    // A single visibility switch removes the glint, sparks and reflected
    // light immediately, even while the last particles are still alive.
    auto markPickup( engine::game::Level& level,
                     engine::game::AssetManagerInterface& assets,
                     glm::vec3 position ) -> engine::game::Entity*
    {
      using engine::game::ParticleEmitter;
      auto light = std::make_unique< engine::game::Light >();
      light->setPosition( position + glm::vec3{ 0, .35F, 0 } );
      light->setColor( { .11F, .86F, 1.F } );
      light->setIntensity( 1.65F );
      light->setRadius( 1.65F );
      light->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      auto* marker = light.get();
      level.add( std::move( light ) );

      auto glint = std::make_unique< ParticleEmitter >( ParticleEmitter::Settings{
          .m_texture = assets.loadTexture( "loot-glint" ),
          .m_launch = { 0, .08F, 0 },
          .m_startSize = { .92F, 1.32F },
          .m_endSize = { .73F, 1.80F },
          .m_startColor = { 1, 1, 1, .80F },
          .m_lifetime = .68F,
          .m_angleSpread = .024F,
          .m_rate = 8,
          .m_inheritVisibility = true } );
      glint->setPosition( position + glm::vec3{ 0, .43F, 0 } );
      auto& glintSource = *glint;
      level.add( std::move( glint ) );
      marker->attachChild( glintSource );
      auto sparks = std::make_unique< ParticleEmitter >( ParticleEmitter::Settings{
          .m_texture = assets.loadTexture( "loot-glint" ),
          .m_launch = { 0, .54F, 0 },
          .m_spread = { .52F, .25F, .47F },
          .m_startSize = { .21F, .22F },
          .m_endSize = { .054F, .11F },
          .m_lifetime = 1.1F,
          .m_spin = 1.6F,
          .m_rate = 17,
          .m_inheritVisibility = true } );
      sparks->setPosition( position + glm::vec3{ 0, .11F, 0 } );
      auto& sparksSource = *sparks;
      level.add( std::move( sparks ) );
      marker->attachChild( sparksSource );
      return marker;
    }

    constexpr glm::vec3 defaultOffset{ 20.0F, 20.0F, 20.0F };
    constexpr float jogSpeed = 4.6F;
    constexpr float runSpeed = 6.0F;
    constexpr float mouseSensitivity = .001F;
    constexpr float sprintHold = .22F;
    // Keep a tap through six complete 50 Hz ticks, including the boundary.
    constexpr float actionBuffer = .125F;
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
    m_startScreen.emplace( tools.assetManager() );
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
      m_levelSounds->playLevelMusic();
      return 1.0F / totalBatches;
    }
    if ( !m_player )
    {
      prepareLevel( tools.assetManager(), *m_levelSounds );
      return static_cast< float >( setupBatches ) / totalBatches;
    }
    if ( !m_district )
      return 1.0F;

    const int completed = m_district->buildNext();
    if ( completed == District::batchCount )
    {
      m_boss = m_district->boss();
      m_district.reset();
    }
    return static_cast< float >( setupBatches + completed ) / totalBatches;
  }

  auto ChainGore::prepareLevel(
      engine::game::AssetManagerInterface& assetManager,
      const LevelSounds& sounds ) -> void
  {
    m_hud.load( assetManager );
    m_goreFlow.load( assetManager );

    engine::game::Level level;

    // Offset the centre so the feet start at ground level.
    auto player =
        std::make_unique< Player >( assetManager.loadModel( "player" ) );
    player->setPosition(
        District::spawnPoint +
        glm::vec3{ 0, player->naturalDimensions().y * 0.5F, 0 } );
    player->setRotation( { 0, -pi * .5F, 0 } );
    player->setWalkSpeed( jogSpeed );
    player->setWalkAcceleration( 110.0F );
    player->setMass( 80.0F );
    player->setUpdatePolicy( engine::game::UpdatePolicy::Always );

    m_player = player.get();
    level.add( std::move( player ) );

    auto chainsaw =
        std::make_unique< Chainsaw >( assetManager.loadModel( "chainsaw" ) );
    m_chainsaw = chainsaw.get();
    chainsaw->setPosition( District::sawPosition );
    chainsaw->setRotation( { 0, pi, 0 } );
    level.add( std::move( chainsaw ) );
    m_sawMarker = markPickup( level, assetManager, District::sawPosition );

    // Distinct camera poses keep a lens switch from interpolating between
    // different viewing distances. Only the active camera submits a view.
    using engine::game::Projection;
    const auto addCamera = [ &level, this ]( Projection projection )
        -> engine::game::Camera*
    {
      auto camera = std::make_unique< engine::game::Camera >();
      camera->setProjection( projection );
      camera->setVisible( false );
      if ( projection != Projection::Perspective )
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
    m_orbit.x = .25F * pi - .28F;
    updateCamera( *m_perspectiveCamera, glm::vec2{ 0.0F } );

    m_viewOffset = m_activeCamera->position() - m_player->position();

    // Reuse the same landscape seed on every visit.
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
    m_recovery.spawn( m_world.activeLevel(), assetManager );
    m_district = std::make_unique< District >(
        m_world.activeLevel(), assetManager, m_destruction, *m_player, sounds,
        m_focus, m_viewOffset, m_fadeRoofs, 1742U );
  }

  auto ChainGore::updateCamera( engine::game::Camera& selected,
                                glm::vec2 orbitDelta ) -> void
  {
    if ( &selected != m_activeCamera )
    {
      m_activeCamera->setVisible( false );
      m_activeCamera = &selected;
      m_activeCamera->setVisible( true );
    }

    // At low angles the eye stops descending, but the gaze can keep tilting
    // up. Keep the player in the lower part of the 50-degree field of view.
    const auto perspective = [ this ]( float yaw, float pitch, float distance,
                                       float pivotHeight ) -> void
    {
      // Keep the longer sight line above low fences in the overview.
      const float eyeHeight =
          m_activeCamera == m_perspectiveCamera ? 1.5F : .40F;
      const float minHeight = eyeHeight - .5F * m_player->naturalDimensions().y;
      const float lowestOrbit =
          std::asin( ( minHeight - pivotHeight ) / distance );
      auto offset =
          orbitOffset( yaw, std::max( pitch, lowestOrbit ), distance );
      offset.y += pivotHeight;
      m_activeCamera->setPosition( m_player->position() + offset );
      m_activeCamera->setRotation(
          { pitch, std::remainder( yaw - pi, 2.F * pi ), 0 } );
    };

    if ( m_activeCamera == m_thirdPersonCamera )
    {
      m_closeOrbit.x =
          std::remainder( m_closeOrbit.x - orbitDelta.x, 2.0F * pi );
      m_closeOrbit.y =
          std::clamp( m_closeOrbit.y + orbitDelta.y, -0.50F, 1.32F );
      perspective( m_closeOrbit.x, m_closeOrbit.y, 3.65F,
                   .28F * m_player->naturalDimensions().y );
      return;
    }

    const float initialPitch = std::atan2(
        defaultOffset.y, std::hypot( defaultOffset.x, defaultOffset.z ) );
    m_orbit.x = std::remainder( m_orbit.x - orbitDelta.x, 2.0F * pi );
    const float minimumPitch =
        m_activeCamera == m_perspectiveCamera ? -.25F : .10F;
    m_orbit.y = std::clamp( m_orbit.y + orbitDelta.y,
                            minimumPitch - initialPitch, 1.42F - initialPitch );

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
    if ( m_activeCamera == m_perspectiveCamera )
      perspective( yaw, pitch, distance, 0.F );
    else
      m_activeCamera->follow( *m_player, orbitOffset( yaw, pitch, distance ) );
  }

  auto ChainGore::canPickUp() const -> bool
  {
    if ( !m_chainsaw || m_player->hasChainsaw() )
      return false;
    const auto hand = m_player->position() + glm::vec3{ 0, .32F, 0 };
    const auto object = m_chainsaw->position();
    return glm::distance( hand, object ) < 1.9F &&
           !m_world.activeLevel().traceSegment( hand, object, m_player );
  }

  auto ChainGore::interact( const LevelSounds& sounds ) -> void
  {
    if ( m_hud.inventoryOpen() || m_hud.mapOpen() )
      return;
    if ( m_recovery.collect( m_player->gore(), *m_player, m_world.activeLevel() ) )
    {
      sounds.playPickup();
      return;
    }
    if ( canPickUp() )
    {
      m_sawMarker->setVisible( false );
      m_player->equipChainsaw( *m_chainsaw );
      sounds.playPickup();
    }
    else if ( !gamepadActive() && m_player->hasChainsaw() )
    {
      m_attackQueued.reset();
      m_player->toggleChainsaw();
    }
  }

  auto ChainGore::updateFocusCamera( float dt ) -> void
  {
    const auto* target = m_focus.target();
    if ( !target )
      return;
    const auto delta = target->position() - m_player->position();
    const float range = std::hypot( delta.x, delta.z );
    const auto yaw = std::atan2( -delta.x, -delta.z );
    // Ease the orbit along the shortest arc onto the line of combat.
    auto& orbit =
        m_activeCamera == m_thirdPersonCamera ? m_closeOrbit : m_orbit;
    const bool close = m_activeCamera == m_thirdPersonCamera;
    const auto offset = close ? 0.F : pi * .25F;
    const auto aim = std::remainder( yaw - offset - orbit.x, 2.F * pi );
    orbit.x = std::remainder(
        orbit.x + std::clamp( aim, -dt * 6.8F, dt * 6.8F ), 2.F * pi );
    const auto angle = orbit.x + offset;
    // Frame both actors, allowing extra headroom for tall targets. Keep the
    // ordinary free camera's orbit so releasing focus preserves the heading.
    const float pitch = close ? .33F : .53F;
    const float distance = std::max(
        close ? 5.F : 11.8F, 4.7F + range * .75F + std::max( delta.y, 0.F ) );
    const auto center = glm::vec3{ -range * std::sin( angle ), delta.y,
                                   -range * std::cos( angle ) } *
                            .42F +
                        glm::vec3{ 0, .18F, 0 };
    m_viewOffset = center + orbitOffset( angle, pitch, distance );
    m_activeCamera->setPosition( m_player->position() + *m_viewOffset );
    m_activeCamera->setRotation(
        { pitch, std::remainder( angle - pi, 2.F * pi ), 0 } );
  }

  auto ChainGore::movementInput() const -> glm::vec2
  {
    if ( gamepadActive() )
      return m_hud.inventoryOpen() ? glm::vec2{} : m_pad.movement();
    const glm::vec2 wasd{
        static_cast< float >( m_rightHeld - m_leftHeld ),
        static_cast< float >( m_forwardHeld - m_backwardHeld ) };
    return glm::clamp( m_arrowMovement + wasd, -1.0F, 1.0F );
  }

  auto ChainGore::updateMovement() -> void
  {
    const auto* target = m_focus.target();
    // A buffered dodge must not steer the current swing.
    const auto movement = m_evadeQueued && m_player->canStartAction()
                              ? *m_evadeQueued
                              : movementInput();
    const bool sprint = m_dodgeSeconds >= sprintHold || m_rKeyHeld ||
                        ( gamepadActive() && m_pad.stickSprint() );
    const bool running = sprint && m_player->canSprint();
    const auto speed = running ? runSpeed : jogSpeed;
    m_player->setWalkSpeed( m_walkHeld ? walkSpeed : speed );
    if ( target )
    {
      const auto delta = target->position() - m_player->position();
      const auto heading = std::atan2( delta.x, delta.z );
      const glm::vec2 forward{ std::sin( heading ), -std::cos( heading ) };
      const glm::vec2 right{ forward.y, -forward.x };
      m_player->setWalkDirection( forward * movement.y + right * movement.x,
                                  heading );
    }
    else if ( m_activeCamera == m_perspectiveCamera ||
              m_activeCamera == m_thirdPersonCamera )
    {
      // Use yaw alone so looking up or down never changes the controls.
      const float yaw = m_activeCamera == m_thirdPersonCamera
                            ? m_closeOrbit.x
                            : pi * 0.25F + m_orbit.x;
      const float c = std::cos( yaw );
      const float s = std::sin( yaw );
      const auto facingYaw =
          !gamepadActive() && m_activeCamera == m_perspectiveCamera
              ? std::optional{ m_activeCamera->rotation().y }
              : std::nullopt;
      m_player->setWalkDirection(
          { c * movement.x - s * movement.y, s * movement.x + c * movement.y },
          facingYaw );
    }
    else
      m_player->setWalkDirection(
          m_activeCamera->screenToGroundDirection( movement ) );
  }

  auto ChainGore::queueAttack( Attack attack ) -> void
  {
    // Remember only the most recent tap, never a sequence of old attacks.
    m_attackQueued = attack;
    m_attackRemaining = actionBuffer;
  }

  auto ChainGore::updateCombat( const LevelSounds& sounds, float dt ) -> void
  {
    if ( m_evadeQueued )
    {
      // Only carry a tap through the last few ticks of another action.
      if ( m_player->canStartAction() )
      {
        m_attackQueued.reset();
        m_player->evade();
        m_evadeQueued.reset();
      }
      else
      {
        m_evadeRemaining -= dt;
        if ( m_evadeRemaining <= 0.F )
          m_evadeQueued.reset();
      }
    }
    using Button = GamepadControls::Button;
    const bool padCombat = gamepadActive() && !m_hud.inventoryOpen();
    const bool guard = m_rightMouseButtonHeld ||
                       ( padCombat && m_pad.held( Button::LeftShoulder ) );
    const bool heavy = m_mouseAttack == Attack::Heavy ||
                       ( padCombat && m_pad.held( Button::RightTrigger ) );
    const bool light = m_mouseAttack == Attack::Light ||
                       ( padCombat && m_pad.held( Button::RightShoulder ) );
    // Only the light cut repeats. Guard takes precedence over auto-repeat.
    auto attack = m_attackQueued;
    if ( !attack && light && !guard && !heavy )
      attack = Attack::Light;
    if ( attack && m_player->trySwing( *attack ) )
    {
      m_attackQueued.reset();
      m_destruction.beginSwing();
      sounds.playChainsawSwing();
    }
    else if ( m_attackQueued && !m_player->isDrawing() )
    {
      m_attackRemaining -= dt;
      if ( m_attackRemaining <= 0.F || m_player->canStartAction() )
        m_attackQueued.reset();
    }
    // At full charge the initial rev has faded before the blade drops.
    if ( m_player->updateHeavyAttack( heavy ) )
      sounds.playChainsawSwing();
    m_player->guard( guard, dt );
  }

  auto ChainGore::readEvent( engine::game::EventReaderInterface& reader,
                             engine::game::EngineToolsInterface& tools,
                             engine::game::Event& event ) -> bool
  {
    if ( !reader.pop( event ) )
      return false;
    if ( event.m_type == engine::game::EventType::Gamepad )
    {
      const bool previous = gamepadActive();
      m_pad.update( event.m_gamepad );
      if ( previous != gamepadActive() )
      {
        // Fall back to the mouse on disconnect, including during loading.
        resetInput();
        tools.setMouseMode( gamepadActive()
                                ? engine::game::MouseMode::Absolute
                                : engine::game::MouseMode::Relative );
      }
    }
    else if ( event.m_key == engine::game::Key::ReleaseAll )
      m_pad.suspend();
    return true;
  }

  auto ChainGore::dodgeButton( bool pressed ) -> void
  {
    if ( pressed )
    {
      m_evadeQueued.reset();
      m_tapDirection = movementInput();
    }
    else if ( m_dodgeHeld && m_dodgeSeconds < sprintHold )
    {
      // The release snapshot can also carry the first stick movement.
      const auto direction = movementInput();
      if ( direction != glm::vec2{} )
        m_tapDirection = direction;
      // Stick travel controls walking speed, never the length of a roll.
      // Keep the direction as the stick springs back through the dead zone.
      m_evadeQueued = gamepadActive() && m_tapDirection != glm::vec2{}
                          ? glm::normalize( m_tapDirection )
                          : m_tapDirection;
      m_evadeRemaining = actionBuffer;
      m_attackQueued.reset();
    }
    m_dodgeHeld = pressed;
    m_dodgeSeconds = 0.F;
  }

  auto ChainGore::handleGamepad( const Targeting::View& view,
                                 const LevelSounds& sounds, bool& resetView )
      -> void
  {
    using Button = GamepadControls::Button;
    if ( m_pad.pressed( Button::Start ) ||
         ( m_hud.inventoryOpen() && m_pad.pressed( Button::East ) ) )
    {
      sounds.playInventory( m_hud.toggleInventory() );
      resetInput();
      return;
    }
    if ( m_hud.inventoryOpen() )
      return;
    if ( m_pad.pressed( Button::East ) || m_pad.released( Button::East ) )
      dodgeButton( m_pad.held( Button::East ) );
    if ( m_pad.pressed( Button::South ) )
      interact( sounds );
    if ( m_pad.pressed( Button::North ) && m_player->hasChainsaw() )
      m_player->toggleChainsaw();
    if ( m_pad.pressed( Button::LeftShoulder ) )
      m_attackQueued.reset();
    if ( m_pad.pressed( Button::RightTrigger ) )
      queueAttack( Attack::Heavy );
    else if ( m_pad.pressed( Button::RightShoulder ) )
      queueAttack( Attack::Light );
    if ( m_pad.pressed( Button::Select ) )
      m_hud.toggleMap();

    if ( m_activeCamera != m_perspectiveCamera &&
         m_activeCamera != m_thirdPersonCamera )
      return;
    if ( m_pad.pressed( Button::RightStick ) )
    {
      const bool locked = m_focus.target() != nullptr;
      m_focus.toggle( view );
      if ( !locked && !m_focus.target() )
      {
        // Without a target R3 brings the camera behind the player.
        const float yaw = m_player->rotation().y + pi;
        if ( m_activeCamera == m_thirdPersonCamera )
          m_closeOrbit = { yaw, closePitch };
        else
          m_orbit = { yaw - pi * .25F, 0.F };
        resetView = true;
      }
    }
    else if ( m_focus.target() && m_pad.flick() != glm::vec2{} )
      m_focus.switchTarget( view, m_pad.flick() );
  }

  auto ChainGore::updateDefeat( engine::game::EngineToolsInterface& tools,
                                double deltaTime,
                                engine::game::EventReaderInterface& events )
      -> void
  {
    engine::game::Event event{};
    if ( !m_defeat )
      return;
    auto& defeat = *m_defeat;
    bool restart = false;
    while ( readEvent( events, tools, event ) )
    {
      const bool key = event.m_type == engine::game::EventType::Keyboard &&
                       event.m_action == engine::game::KeyAction::Pressed &&
                       event.m_key != engine::game::Key::ReleaseAll;
      const bool pad = event.m_type == engine::game::EventType::Gamepad &&
                       gamepadActive() && m_pad.anyPressed();
      if ( ( key || pad ) && defeat.ready() )
        restart = true;
    }
    if ( restart )
    {
      resetLevel();
      m_loadingScreen.emplace( tools.assetManager() );
      m_loadingScreen->update( tools.viewportDimensions(), 0.F, 0. );
      return;
    }
    // Only the final pose and screen fade advance after defeat.
    m_player->update( deltaTime );
    m_hud.updateDamage( *m_player );
    if ( m_player->hasChainsaw() )
      m_player->placeChainsaw();
    if ( m_viewOffset )
      m_activeCamera->setPosition( m_player->position() + *m_viewOffset );
    defeat.update( tools.viewportDimensions(),
                   static_cast< float >( deltaTime ) );
  }

  auto ChainGore::resetInput() -> void
  {
    m_pad.suspend();
    m_mouseDeltaHistory = {};
    m_arrowMovement = glm::vec2{ 0.0F };
    m_forwardHeld = m_backwardHeld = m_leftHeld = m_rightHeld = false;
    m_walkHeld = false;
    m_rKeyHeld = m_leftShiftHeld = m_rightShiftHeld = false;
    m_dodgeHeld = m_rightMouseButtonHeld = false;
    m_mouseAttack.reset();
    m_dodgeSeconds = 0.F;
    m_tapDirection = {};
    m_evadeQueued.reset();
    m_evadeRemaining = 0.F;
    m_attackRemaining = 0.F;
    m_attackQueued.reset();
  }

  auto ChainGore::update( engine::game::EngineToolsInterface& tools,
                          double deltaTime,
                          engine::game::EventReaderInterface& eventReader )
      -> void
  {
    using engine::game::Key;
    engine::game::Event event{};
    const auto viewport = tools.viewportDimensions();
    if ( m_defeat )
    {
      updateDefeat( tools, deltaTime, eventReader );
      return;
    }
    if ( m_startScreen || m_loadingScreen )
    {
      if ( m_startScreen )
        m_startScreen->layout( viewport );
      bool start = false;
      while ( readEvent( eventReader, tools, event ) )
      {
        if ( event.m_type == engine::game::EventType::Keyboard &&
             event.m_key == Key::Escape &&
             event.m_action == engine::game::KeyAction::Pressed )
        {
          tools.requestExit();
          return;
        }

        if ( m_startScreen && m_startScreen->handleInput( event, m_pad ) )
          start = true;
      }

      if ( m_startScreen )
      {
        if ( !start )
          return;
        m_gamepadSelected = m_startScreen->gamepadSelected();
        m_pad.suspend();
        tools.requestFullscreen();
        if ( !gamepadActive() )
          tools.setMouseMode( engine::game::MouseMode::Relative );
        m_loadingScreen.emplace( tools.assetManager() );
        m_startScreen.reset();
        m_loadingScreen->update( viewport, 0.F, 0.0 );
        return;
      }

      m_loadingScreen->update( viewport, loadNextBatch( tools ), deltaTime );
      if ( !m_loadingScreen->isProgressComplete() )
        return;
      m_pad.suspend();
      if ( m_loadingScreen->isFinished() )
        m_loadingScreen.reset();
    }

    if ( !m_player || !m_activeCamera || !m_levelSounds || !m_chainsaw )
      return;
    const float aspectRatio = viewport.y > 0.F ? viewport.x / viewport.y : 0.F;
    const auto dt = static_cast< float >( deltaTime );
    auto* selected = m_activeCamera;
    const bool wasFocused = m_focus.target() != nullptr;
    const Targeting::View view{ .m_player = *m_player,
                                .m_camera = *m_activeCamera,
                                .m_level = m_world.activeLevel(),
                                .m_aspect = aspectRatio };
    glm::vec2 mouseDelta{ 0.0F };
    bool resetView = false;

    while ( readEvent( eventReader, tools, event ) )
    {
      if ( event.m_type == engine::game::EventType::MouseMotion )
      {
        if ( !gamepadActive() )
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
        resetInput();
        mouseDelta = glm::vec2{ 0.0F };
      }
      else if ( event.m_type == engine::game::EventType::Gamepad )
      {
        if ( gamepadActive() )
          handleGamepad( view, *m_levelSounds, resetView );
      }
      else if ( event.m_key == Key::I && pressed )
      {
        m_levelSounds->playInventory( m_hud.toggleInventory() );
        if ( gamepadActive() )
          resetInput();
      }
      else if ( event.m_key == Key::M && pressed )
        m_hud.toggleMap();
      else if ( event.m_key == Key::H && pressed )
        m_fadeRoofs = !m_fadeRoofs;
      else if ( event.m_key == Key::B && pressed )
        selected = m_perspectiveCamera;
      else if ( event.m_key == Key::T && pressed )
        selected = m_telephotoCamera;
      else if ( event.m_key == Key::G && pressed &&
                selected != m_thirdPersonCamera )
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
      // Linux exposes the DualShock touchpad as a separate pointing
      // device. Only interpret its click as a map key in controller mode.
      else if ( gamepadActive() )
      {
        if ( event.m_key == Key::MouseLeft && pressed && !m_hud.inventoryOpen() )
          m_hud.toggleMap();
        continue;
      }
      else if ( event.m_key == Key::W )
        m_forwardHeld = pressed;
      else if ( event.m_key == Key::S )
        m_backwardHeld = pressed;
      else if ( event.m_key == Key::A )
        m_leftHeld = pressed;
      else if ( event.m_key == Key::D )
        m_rightHeld = pressed;
      else if ( event.m_key == Key::Space )
        dodgeButton( pressed );
      else if ( event.m_key == Key::MouseLeft )
      {
        if ( pressed )
        {
          m_mouseAttack = m_leftShiftHeld || m_rightShiftHeld ? Attack::Heavy
                                                              : Attack::Light;
          queueAttack( *m_mouseAttack );
        }
        else
          m_mouseAttack.reset();
      }
      else if ( event.m_key == Key::MouseRight )
      {
        m_rightMouseButtonHeld = pressed;
        if ( pressed )
          m_attackQueued.reset();
      }
      else if ( event.m_key == Key::V )
        m_walkHeld = pressed;
      else if ( event.m_key == Key::R )
        m_rKeyHeld = pressed;
      else if ( event.m_key == Key::ShiftLeft )
        m_leftShiftHeld = pressed;
      else if ( event.m_key == Key::ShiftRight )
        m_rightShiftHeld = pressed;
      else if ( event.m_key == Key::MouseMiddle && pressed &&
                ( selected == m_perspectiveCamera ||
                  selected == m_thirdPersonCamera ) )
        m_focus.toggle( view );
      else if ( event.m_key == Key::E && pressed )
        interact( *m_levelSounds );
      else if ( event.m_key == Key::Left )
        m_arrowMovement.x = pressed ? -1.0F : 0.0F;
      else if ( event.m_key == Key::Right )
        m_arrowMovement.x = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == Key::Up )
        m_arrowMovement.y = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == Key::Down )
        m_arrowMovement.y = pressed ? -1.0F : 0.0F;

      // Preserve intent if the stick or WASD returns to neutral first.
      if ( m_dodgeHeld && m_dodgeSeconds < sprintHold )
      {
        const auto direction = movementInput();
        if ( direction != glm::vec2{} )
          m_tapDirection = direction;
      }
    }

    if ( selected != m_activeCamera )
      m_focus.clear();
    m_focus.update( view, wasFocused ? mouseDelta : glm::vec2{}, dt );
    const bool focusedBeforeCombat = m_focus.target() != nullptr;
    if ( focusedBeforeCombat )
    {
      m_mouseDeltaHistory = {};
      updateFocusCamera( dt );
    }
    else
    {
      if ( wasFocused )
      {
        mouseDelta = {};
        resetView = true;
      }
      // Mouse events arrive in display-sized batches. Share each delta across
      // five simulation ticks, preserving total travel even after input stops.
      if ( resetView )
        m_mouseDeltaHistory = {};
      std::ranges::rotate( m_mouseDeltaHistory, m_mouseDeltaHistory.end() - 1 );
      m_mouseDeltaHistory.front() = mouseDelta;
      mouseDelta =
          std::accumulate( m_mouseDeltaHistory.begin(),
                           m_mouseDeltaHistory.end(), glm::vec2{ 0.0F } ) /
          static_cast< float >( m_mouseDeltaHistory.size() );

      const auto orbitDelta =
          gamepadActive()
              ? ( m_hud.inventoryOpen() ? glm::vec2{} : m_pad.look( dt ) )
              : mouseDelta * mouseSensitivity;
      if ( resetView || selected != m_activeCamera ||
           orbitDelta != glm::vec2{} )
      {
        updateCamera( *selected, orbitDelta );
        // Walls use the eye offset to test the sight line after movement.
        if ( m_activeCamera == m_orthographicCamera )
          m_viewOffset.reset();
        else
          m_viewOffset = m_activeCamera->position() - m_player->position();
      }
    }
    if ( m_dodgeHeld )
      m_dodgeSeconds = std::min( sprintHold, m_dodgeSeconds + dt );
    updateMovement();
    updateCombat( *m_levelSounds, dt );
    m_chainsaw->updateMotor( deltaTime, *m_player, *m_levelSounds );
    // Sample the same swing as the motor before the animation can end this tick.
    m_hud.updateTanks( deltaTime, *m_player, *m_activeCamera );

    const bool bossWasAlive = m_boss && m_boss->health().alive();
    m_world.update( deltaTime, m_activeCamera, aspectRatio );
    m_hud.updateDamage( *m_player );
    // Free look follows the resolved player position, including wall slides.
    if ( m_viewOffset && ( m_activeCamera == m_perspectiveCamera ||
                           m_activeCamera == m_thirdPersonCamera ) )
      m_activeCamera->setPosition( m_player->position() + *m_viewOffset );
    if ( !m_player->health().alive() )
    {
      m_focus.clear();
      m_recovery.leave( m_player->gore(), m_player->position() );
      m_levelSounds->playDefeat();
      m_defeat.emplace( tools.assetManager() );
      m_defeat->update( viewport, 0.F );
      return;
    }
    if ( m_player->hasChainsaw() )
    {
      m_player->placeChainsaw();
      if ( const int damage = m_player->bladeDamage(); damage > 0 )
      {
        m_destruction.sweep( m_chainsaw->blade(), m_player->position(), damage,
                             *m_levelSounds );
      }
      // Resolve new hits in the same tick, after tracing the whole sweep.
      m_destruction.advanceBreaks( m_world.activeLevel(), dt, *m_levelSounds );
    }
    if ( focusedBeforeCombat && !m_focus.target() )
    {
      updateCamera( *m_activeCamera, {} );
      if ( m_activeCamera != m_orthographicCamera )
        m_viewOffset = m_activeCamera->position() - m_player->position();
    }
    auto& balance = m_player->gore();
    const auto arrival = m_goreFlow.update(
        balance, m_player->position() + glm::vec3{ 0, .32F, 0 }, dt );
    const bool bossDefeated = bossWasAlive && !m_boss->health().alive();
    m_hud.updateVictory( bossDefeated, dt );
    m_hud.updateGore( arrival.m_amount, arrival.m_recovered, dt );
    balance.clearGains();
    const bool recover = m_recovery.inReach( *m_player, m_world.activeLevel() );
    Hud::Status status{
        .m_pickup = !recover && canPickUp(),
        .m_recover = recover,
        .m_gamepad = gamepadActive(),
        .m_focus = m_focus.marker( *m_activeCamera, aspectRatio ),
        .m_boss = std::nullopt };
    if ( m_boss && m_boss->health().alive() &&
         ( m_boss->engaged() || m_focus.target() == m_boss ) )
      status.m_boss = m_boss->health().fraction();
    m_hud.layout( viewport, *m_player, status );
  }

  auto ChainGore::draw( const engine::game::EngineToolsInterface& tools, engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    if ( m_startScreen )
    {
      m_startScreen->draw( renderer );
      return;
    }
    const auto viewport = tools.viewportDimensions();
    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    if ( !m_loadingScreen || m_loadingScreen->isProgressComplete() )
    {
      if ( m_defeat || !m_hud.drawOverview( renderer, m_world ) )
      {
        if ( m_player )
          renderer.setCollisionDebugRange( m_player->position(), 10.F );
        m_world.draw( renderer, m_activeCamera, aspectRatio );
        m_destruction.draw( renderer );
        if ( !m_defeat )
          m_goreFlow.draw( renderer );
        if ( m_defeat )
          m_defeat->draw( renderer );
        else
          m_hud.draw( renderer, m_world );
      }
      // A fatal hit and an open map both bypass the ordinary HUD.
      m_hud.drawDamage( renderer );
    }
    if ( m_loadingScreen )
      m_loadingScreen->draw( renderer );
  }

  auto ChainGore::terminate() -> void
  {
    m_startScreen.reset();
    m_gamepadSelected = false;
    m_pad = {};
    m_recovery = {};
    resetLevel();
  }

  auto ChainGore::resetLevel() -> void
  {
    m_district.reset();
    m_defeat.reset();
    m_focus = {};
    m_boss = nullptr;
    m_world = {};
    m_viewOffset.reset();
    m_loadingScreen.reset();
    m_levelSounds.reset();

    resetInput();
    m_fadeRoofs = true;
    m_destruction = {};
    m_chainsaw = nullptr;
    m_sawMarker = nullptr;
    m_player = nullptr;
    m_activeCamera = nullptr;
    m_orthographicCamera = m_perspectiveCamera = m_telephotoCamera = nullptr;
    m_thirdPersonCamera = nullptr;
    m_orbit = glm::vec2{ 0.0F };
  }
}  // namespace chaingore
