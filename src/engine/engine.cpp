#include "engine.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <stdexcept>
#include <utility>

#include "debug_keys.h"
#include "engine/game/asset_id.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/event.h"
#include "engine/game/game_interface.h"
#include "engine/game/sound_engine_interface.h"
#include "engine/renderer/performance_metrics.h"
#include "engine/renderer/renderer_interface.h"
#include "platform/platform.h"
#include "tools/asset_manager.h"
#include "tools/event_queue.h"

namespace engine
{
  Engine::Engine( std::filesystem::path assetRoot )
      : m_resourceReleaseQueue{
            std::make_shared< tools::ResourceReleaseQueue >() },
        m_assetManager{
            std::move( assetRoot ), m_resourceReleaseQueue,
            [ this ]( game::AssetType type, game::AssetId id ) -> void
            {
              // SoundEngine reads sounds on preload or playback.
              if ( type != game::AssetType::Sound && m_renderer )
                m_renderer->registerResource( type, id );
            } },
        m_soundEngine{ m_assetManager }
  {
  }

  Engine::~Engine() = default;

  auto Engine::assetManager() -> game::AssetManagerInterface&
  {
    return m_assetManager;
  }

  auto Engine::soundEngine() -> game::SoundEngineInterface&
  {
    return m_soundEngine;
  }

  auto Engine::viewportDimensions() const -> glm::vec2
  {
    return platform::Platform::viewportDimensions();
  }

  auto Engine::setMouseMode( game::MouseMode mode ) -> void
  {
    platform::Platform::setMouseMode( mode );
  }

  auto Engine::requestFullscreen() -> void
  {
    platform::Platform::requestFullscreen();
  }

  auto Engine::requestExit() -> void
  {
    m_terminationRequested = true;
  }

  auto Engine::setDebugKeys( DebugKeys keys ) -> void
  {
    const std::array bindings{ keys.m_metrics, keys.m_maximum, keys.m_current,
                               keys.m_natural, keys.m_mesh };
    for ( const auto key : bindings )
    {
      if ( !key )
        continue;
      if ( key == game::Key::ReleaseAll || key == game::Key::Other )
        throw std::invalid_argument( "Debug shortcuts require a specific key" );
      if ( std::ranges::count( bindings, key ) > 1 )
        throw std::invalid_argument( "Duplicate debug shortcut" );
    }
    m_debugKeys = keys;
  }

  auto Engine::run( std::unique_ptr< game::GameInterface > game,
                    std::unique_ptr< renderer::RendererInterface > renderer ) -> void
  {
    if ( !game )
      throw std::invalid_argument( "Game is required" );

    releaseResources();
    m_game = std::move( game );
    m_renderer = std::move( renderer );

    m_terminationRequested = false;
    m_paused = false;

    m_simulationTime = 0.0;
    m_tickAccumulator = 0.0;

    try
    {
      if ( m_renderer )
      {
        m_renderer->setAssetReader( m_assetManager );
        m_assetManager.registerLiveAssets();
      }
      m_game->initialize( *this );
    }
    catch ( ... )
    {
      shutdown();

      throw;
    }

    if ( m_terminationRequested )
    {
      shutdown();

      return;
    }

    m_lastFrameTime = platform::Platform::time();
    m_sampleStartTime = m_lastFrameTime;
    m_frameCount = 0;
    m_tickCount = 0;
    m_tickSeconds = 0.0;
    m_renderSeconds = 0.0;

    platform::Platform::run( *this, m_inputQueue );
  }

  auto Engine::setPaused( bool paused ) -> void
  {
    m_paused = paused;
    m_soundEngine.setPaused( paused );
    m_lastFrameTime = platform::Platform::time();

    m_sampleStartTime = m_lastFrameTime;
    m_frameCount = 0;
    m_tickCount = 0;
    m_tickSeconds = 0.0;
    m_renderSeconds = 0.0;

    if ( paused )
      m_inputQueue.push( { .m_key = game::Key::ReleaseAll,
                           .m_timestampMs = m_lastFrameTime * 1000.0 } );
  }

  auto Engine::processInput( double tickStartMs ) -> void
  {
    const bool metricsVisible = m_metrics.m_visible;
    while ( !m_inputQueue.empty() )
    {
      const auto& event = m_inputQueue.front();
      if ( !consumeDebugKey( m_debugKeys, event, m_metrics, m_collisionDebug ) )
        m_inputProcessor.process( event, m_eventQueue, tickStartMs );
      m_inputQueue.pop();
    }

    if ( m_renderer )
    {
      if ( metricsVisible != m_metrics.m_visible )
        m_renderer->setPerformanceMetrics( m_metrics );
      m_renderer->setCollisionDebug( m_collisionDebug );
    }
    m_eventQueue.swapQueues();
  }

  auto Engine::processFrame( double frameTime ) -> bool
  {
    if ( !m_game )
      return false;
    if ( m_paused && !m_terminationRequested )
      return true;

    platform::Platform::pollGamepad( m_inputQueue );
    constexpr double dt = 1.0 / 50.0;
    // The first browser frame can predate initialization or a resume.
    const double newTime = std::max( frameTime, m_lastFrameTime );

    double deltaTime = newTime - m_lastFrameTime;
    m_lastFrameTime = newTime;

    if ( deltaTime > 0.25 )
      deltaTime = 0.25;

    m_tickAccumulator += deltaTime;

    // Ticks
    while ( m_tickAccumulator >= dt && !m_terminationRequested )
    {
      m_tickAccumulator -= dt;
      const double tickStart = platform::Platform::time();

      if ( m_renderer )
        m_renderer->beginTick();

      releaseResources();
      // Map this simulation step to the platform clock, even after a pause
      // or when several ticks run in one frame.
      const double tickStartMs = ( newTime - m_tickAccumulator - dt ) * 1000.0;
      processInput( tickStartMs );
      m_game->update( *this, dt, m_eventQueue );

      if ( m_renderer && !m_terminationRequested )
        m_game->draw( *this, *m_renderer );

      if ( m_renderer )
        m_renderer->endTick();

      m_tickSeconds += platform::Platform::time() - tickStart;
      ++m_tickCount;
      m_simulationTime += dt;
    }

    if ( m_terminationRequested )
    {
      shutdown();
      return false;
    }

    // Render
    if ( m_renderer )
    {
      const double renderStart = platform::Platform::time();
      m_renderer->render( m_tickAccumulator / dt );
      m_renderSeconds += platform::Platform::time() - renderStart;
      ++m_frameCount;
    }

    // Performance metrics for the renderer
    const double sampleEnd = platform::Platform::time();
    const double elapsed = sampleEnd - m_sampleStartTime;

    if ( elapsed >= 1.0 )
    {
      if ( m_renderer )
      {
        m_metrics.m_fps = static_cast< double >( m_frameCount ) / elapsed;
        m_metrics.m_tps = static_cast< double >( m_tickCount ) / elapsed;
        m_metrics.m_tickMs =
            m_tickCount
                ? m_tickSeconds * 1000.0 / static_cast< double >( m_tickCount )
                : 0.0;
        m_metrics.m_renderMs = m_frameCount
                                   ? m_renderSeconds * 1000.0 /
                                         static_cast< double >( m_frameCount )
                                   : 0.0;
        m_renderer->setPerformanceMetrics( m_metrics );
      }

      m_sampleStartTime = sampleEnd;
      m_frameCount = 0;
      m_tickCount = 0;
      m_tickSeconds = 0.0;
      m_renderSeconds = 0.0;
    }

    return true;
  }

  auto Engine::releaseResources() -> void
  {
    // The previous submissions have been discarded. No rendering takes
    // place between this point and completion of the next submission set.
    while ( const auto release = m_resourceReleaseQueue->pop() )
    {
      const auto [ type, id ] = *release;
      if ( !m_assetManager.removeReleasedAsset( type, id ) )
        continue;
      if ( type == game::AssetType::Sound )
        m_soundEngine.releaseSound( id );
      else if ( m_renderer )
        m_renderer->unregisterResource( type, id );
    }
  }

  auto Engine::shutdown() -> void
  {
    // Discard the last submissions before destroying their entities.
    if ( m_renderer )
    {
      m_renderer->beginTick();
      m_renderer->endTick();
    }

    if ( m_game != nullptr )
    {
      m_game->terminate();
      m_game.reset();
    }

    releaseResources();
    m_renderer.reset();

    platform::Platform::terminate();
  }
}  // namespace engine
