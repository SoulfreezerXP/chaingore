#include "engine/engine.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/event_queue.h"
#include "engine/game_interface.h"
#include "engine/material.h"
#include "engine/model.h"
#include "engine/model_creator.h"
#include "engine/platform/platform.h"
#include "engine/renderer.h"
#include "engine/world.h"

namespace engine
{
  Engine::Engine( std::filesystem::path assetRoot )
      : m_modelLoader{ std::move( assetRoot ) }
  {
  }

  Engine::~Engine() = default;

  auto Engine::add( std::unique_ptr< World > world ) -> void
  {
    m_worlds.push_back( std::move( world ) );
  }

  auto Engine::activateWorld( std::size_t index ) -> void
  {
    if ( index >= m_worlds.size() )
      throw std::out_of_range( "Invalid world index" );
    m_activeWorldIndex = index;
  }

  auto Engine::activeWorld() -> World&
  {
    if ( !m_activeWorldIndex )
      throw std::logic_error( "No active world" );
    return *m_worlds.at( *m_activeWorldIndex );
  }

  auto Engine::viewportDimensions() const -> glm::vec2
  {
    return Platform::viewportDimensions();
  }

  auto Engine::loadMaterial( std::string_view id )
      -> std::shared_ptr< const Material >
  {
    return m_modelLoader.loadMaterial( id );
  }

  auto Engine::loadModel( std::string_view id ) -> std::shared_ptr< const Model >
  {
    for ( const auto& existing : m_models )
      if ( existing->id() == id )
        return existing;
    auto model = std::make_shared< const Model >( m_modelLoader.load( id ) );
    m_models.push_back( model );
    return model;
  }

  auto Engine::createModel( std::string_view id, ModelShape shape,
                            glm::vec3 dimensions,
                            std::shared_ptr< const Material > material )
      -> std::shared_ptr< const Model >
  {
    for ( const auto& existing : m_models )
      if ( existing->id() == id )
        throw std::invalid_argument( "Model ID already exists" );

    auto model = std::make_shared< const Model >(
        ModelCreator::create( std::string{ id }, shape, dimensions,
                              std::move( material ) ) );
    m_models.push_back( model );
    return model;
  }

  auto Engine::run( std::unique_ptr< GameInterface > game,
                    std::unique_ptr< Renderer > renderer ) -> void
  {
    if ( !game )
      throw std::invalid_argument( "Game is required" );
    m_game = std::move( game );
    m_renderer = std::move( renderer );
    m_terminationRequested = false;
    m_paused = false;
    m_previousTime = -1.0;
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

    Platform::run( *this, m_inputQueue );
  }

  auto Engine::terminate() -> void
  {
    m_terminationRequested = true;
  }

  auto Engine::setPaused( bool paused ) -> void
  {
    m_paused = paused;
    m_previousTime = -1.0;

    if ( paused )
      m_inputQueue.push( { .m_key = Key::ReleaseAll } );
  }

  auto Engine::loop( double time ) -> bool
  {
    if ( m_paused && !m_terminationRequested )
      return true;

    constexpr double tickTime = 1000.0 / 50.0;
    constexpr double maxFrameTime = 100.0;

    if ( m_previousTime >= 0.0 )
    {
      const auto elapsed = std::max( time - m_previousTime, 0.0 );
      m_accumulator += std::min( elapsed, maxFrameTime );
    }

    m_previousTime = time;

    while ( m_accumulator >= tickTime && !m_terminationRequested )
    {
      // TODO: Preserve the previous simulation state before each tick, even
      // without rendering.
      m_inputProcessor.process( m_inputQueue, m_eventQueue );
      m_eventQueue.swapQueues();

      if ( m_renderer )
        m_renderer->beginTick();

      const auto deltaTime = tickTime / 1000.0;
      m_game->update( *this, deltaTime, m_eventQueue );

      if ( m_renderer )
      {
        if ( !m_terminationRequested )
          m_game->draw( *this, *m_renderer );
        m_renderer->endTick();
      }

      m_accumulator -= tickTime;
    }

    if ( m_terminationRequested )
    {
      shutdown();
      return false;
    }

    if ( m_renderer )
      m_renderer->render( m_accumulator / tickTime );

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

    m_activeWorldIndex.reset();
    m_worlds.clear();
    m_models.clear();

    Platform::terminate();
  }
}  // namespace engine
