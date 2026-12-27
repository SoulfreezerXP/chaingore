#include "engine.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/event.h"
#include "engine/game/game_interface.h"
#include "engine/game/sound_manager_interface.h"
#include "engine/renderer/performance_metrics.h"
#include "engine/renderer/renderer_interface.h"
#include "platform/platform.h"
#include "tools/asset_manager.h"
#include "tools/event_queue.h"

namespace engine
{
  Engine::Engine( std::filesystem::path assetRoot )
      : m_releases{ std::make_shared< tools::ResourceReleaseQueue >() },
        m_assets{ std::move( assetRoot ), m_releases,
                  [ this ]( game::AssetType type, game::AssetId id ) -> void
                  {
                    if ( m_renderer )
                      m_renderer->registerResource( type, id );
                  } },
        m_sounds{ m_assets.m_loader }
  {
  }

  Engine::~Engine() = default;

  auto Engine::assetManager() -> game::AssetManagerInterface&
  {
    return m_assets;
  }

  auto Engine::sounds() -> game::SoundManagerInterface&
  {
    return m_sounds;
  }

  auto Engine::viewportDimensions() const -> glm::vec2
  {
    return platform::Platform::viewportDimensions();
  }

  auto Engine::requestExit() -> void
  {
    m_terminationRequested = true;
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

    m_t = 0.0;
    m_currentTime = 0.0;
    m_accumulator = 0.0;

    try
    {
      if ( m_renderer )
      {
        m_renderer->setAssetManager( m_assets );
        m_assets.registerLiveAssets();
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

    m_sampleStart = platform::Platform::time();
    m_frames = 0;
    m_ticks = 0;
    m_tickSeconds = 0.0;
    m_renderSeconds = 0.0;

    platform::Platform::run( *this, m_inputQueue );
  }

  auto Engine::setPaused( bool paused ) -> void
  {
    m_paused = paused;
    platform::Platform::pauseSounds( paused );
    m_currentTime = platform::Platform::time();

    m_sampleStart = m_currentTime;
    m_frames = 0;
    m_ticks = 0;
    m_tickSeconds = 0.0;
    m_renderSeconds = 0.0;

    if ( paused )
      m_inputQueue.push( { .m_key = game::Key::ReleaseAll } );
  }

  auto Engine::loop( double frameTime ) -> bool
  {
    if ( m_paused && !m_terminationRequested )
      return true;

    constexpr double dt = 1.0 / 50.0;
    // The first browser frame can predate initialization or a resume.
    const double newTime = std::max( frameTime, m_currentTime );

    double deltaTime = newTime - m_currentTime;
    m_currentTime = newTime;

    if ( deltaTime > 0.25 )
      deltaTime = 0.25;

    m_accumulator += deltaTime;

    // Ticks
    while ( m_accumulator >= dt && !m_terminationRequested )
    {
      m_accumulator -= dt;
      const double tickStart = platform::Platform::time();

      if ( m_renderer )
        m_renderer->beginTick();

      releaseResources();
      m_inputProcessor.process( m_inputQueue, m_eventQueue );
      m_eventQueue.swapQueues();
      m_game->update( *this, dt, m_eventQueue );

      if ( m_renderer && !m_terminationRequested )
        m_game->draw( *this, *m_renderer );

      if ( m_renderer )
        m_renderer->endTick();

      m_tickSeconds += platform::Platform::time() - tickStart;
      ++m_ticks;
      m_t += dt;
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
      m_renderer->render( m_accumulator / dt );
      m_renderSeconds += platform::Platform::time() - renderStart;
      ++m_frames;
    }

    // Performance metrics for the renderer
    const double sampleEnd = platform::Platform::time();
    const double elapsed = sampleEnd - m_sampleStart;

    if ( elapsed >= 1.0 )
    {
      if ( m_renderer )
        m_renderer->setPerformanceMetrics(
            renderer::PerformanceMetrics{
                .m_fps = static_cast< double >( m_frames ) / elapsed,
                .m_tps = static_cast< double >( m_ticks ) / elapsed,
                .m_tickMs = m_ticks ? m_tickSeconds * 1000.0 /
                                        static_cast< double >( m_ticks ) : 0.0,
                .m_renderMs = m_frames ? m_renderSeconds * 1000.0 /
                                            static_cast< double >( m_frames ) : 0.0 } );

      m_sampleStart = sampleEnd;
      m_frames = 0;
      m_ticks = 0;
      m_tickSeconds = 0.0;
      m_renderSeconds = 0.0;
    }

    return true;
  }

  auto Engine::releaseResources() -> void
  {
    // The previous submissions have been discarded. No rendering takes
    // place between this point and completion of the next submission set.
    for ( std::size_t i = 0; i < m_releases->m_count; ++i )
    {
      const auto [ type, id ] = m_releases->m_slots[ i ];
      if ( m_assets.remove( type, id ) && m_renderer )
        m_renderer->unregisterResource( type, id );
    }
    m_releases->m_count = 0;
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
