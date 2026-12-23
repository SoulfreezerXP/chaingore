#include "engine/engine.h"

#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/event_queue.h"
#include "engine/game/event.h"
#include "engine/game/model_shape.h"
#include "engine/game/game_interface.h"
#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/model_creator.h"
#include "engine/renderer/performance_metrics.h"
#include "engine/platform/platform.h"
#include "engine/renderer/renderer_interface.h"

namespace engine
{
  Engine::Engine( std::filesystem::path assetRoot )
      : m_modelLoader{ std::move( assetRoot ) }
  {
  }

  Engine::~Engine() = default;

  auto Engine::viewportDimensions() const -> glm::vec2
  {
    return platform::Platform::viewportDimensions();
  }

  auto Engine::loadMaterial( std::string_view id )
      -> std::shared_ptr< const game::Material >
  {
    return m_modelLoader.loadMaterial( id );
  }

  auto Engine::loadModel( std::string_view id ) -> std::shared_ptr< const game::Model >
  {
    for ( const auto& existing : m_models )
      if ( existing->id() == id )
        return existing;

    auto model = std::make_shared< const game::Model >( m_modelLoader.load( id ) );
    m_models.push_back( model );

    return model;
  }

  auto Engine::createModel( std::string_view id, game::ModelShape shape,
                            glm::vec3 dimensions,
                            std::shared_ptr< const game::Material > material )
      -> std::shared_ptr< const game::Model >
  {
    for ( const auto& existing : m_models )
      if ( existing->id() == id )
        throw std::invalid_argument( "Model ID already exists" );

    auto model = std::make_shared< const game::Model >(
        ModelCreator::create( std::string{ id }, shape, dimensions,
                              std::move( material ) ) );
    m_models.push_back( model );

    return model;
  }

  auto Engine::run( std::unique_ptr< game::GameInterface > game,
                    std::unique_ptr< renderer::RendererInterface > renderer ) -> void
  {
    if ( !game )
      throw std::invalid_argument( "Game is required" );

    m_game = std::move( game );
    m_renderer = std::move( renderer );

    m_terminationRequested = false;
    m_paused = false;

    m_t = 0.0;
    m_currentTime = 0.0;
    m_accumulator = 0.0;

    try
    {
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

  auto Engine::terminate() -> void
  {
    m_terminationRequested = true;
  }

  auto Engine::setPaused( bool paused ) -> void
  {
    m_paused = paused;
    m_currentTime = platform::Platform::time();

    m_sampleStart = m_currentTime;
    m_frames = 0;
    m_ticks = 0;
    m_tickSeconds = 0.0;
    m_renderSeconds = 0.0;

    if ( paused )
      m_inputQueue.push( { .m_key = game::Key::ReleaseAll } );
  }

  auto Engine::loop() -> bool
  {
    if ( m_paused && !m_terminationRequested )
      return true;

    constexpr double dt = 1.0 / 50.0;
    const double newTime = platform::Platform::time();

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

      m_game->saveOldStates();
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

  auto Engine::shutdown() -> void
  {
    m_renderer.reset();

    if ( m_game != nullptr )
    {
      m_game->terminate();
      m_game.reset();
    }

    m_models.clear();

    platform::Platform::terminate();
  }
}  // namespace engine
