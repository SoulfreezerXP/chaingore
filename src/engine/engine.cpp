#include "engine/engine.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string_view>
#include <utility>

#include "engine/event_queue.h"
#include "engine/game_interface.h"
#include "engine/model.h"
#include "engine/platform/platform.h"
#include "engine/world.h"

namespace engine
{
  Engine::Engine( std::filesystem::path assetRoot )
      : m_modelLoader{ std::move( assetRoot ) }
  {
  }

  auto Engine::add( std::unique_ptr< World > world ) -> void
  {
    m_worlds.push_back( std::move( world ) );
  }

  auto Engine::activateWorld( std::size_t index ) -> void
  {
    m_activeWorld = m_worlds.at( index ).get();
  }

  auto Engine::activeWorld() -> World&
  {
    return *m_activeWorld;
  }

  auto Engine::loadModel( std::string_view id ) -> const Model&
  {
    for ( const auto& existing : m_models )
    {
      if ( existing->id() == id )
      {
        return *existing;
      }
    }
    auto model = std::make_unique< Model >( m_modelLoader.load( id ) );
    m_models.push_back( std::move( model ) );
    return *m_models.back();
  }

  auto Engine::run( GameInterface& game ) -> void
  {
    m_game = &game;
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
    {
      m_inputQueue.push( { .m_key = Key::ReleaseAll } );
    }
  }

  auto Engine::loop( double time ) -> bool
  {
    if ( m_paused && !m_terminationRequested )
    {
      return true;
    }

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
      m_inputProcessor.process( m_inputQueue, m_eventQueue );
      m_eventQueue.swapQueues();
      const auto deltaTime = tickTime / 1000.0;
      m_game->update( deltaTime, m_eventQueue );
      if ( !m_terminationRequested && m_activeWorld != nullptr )
      {
        m_activeWorld->update( deltaTime );
      }
      // TODO: Publish fixed-tick presentation snapshots to the renderer so
      // interpolation also works when several simulation ticks precede one frame.
      m_accumulator -= tickTime;
    }

    if ( m_terminationRequested )
    {
      shutdown();
      return false;
    }

    // TODO: Submit and render once per display frame, independently of ticks,
    // with interpolation alpha = m_accumulator / tickTime.
    return true;
  }

  auto Engine::shutdown() -> void
  {
    if ( m_game != nullptr )
    {
      m_game->terminate();
      m_game = nullptr;
    }
    m_activeWorld = nullptr;
    m_worlds.clear();
    m_models.clear();
    Platform::terminate();
  }
}  // namespace engine
