#include "engine/engine.h"

#include <algorithm>

#include "engine/event_queue.h"
#include "engine/game_interface.h"
#include "engine/platform/platform.h"

namespace engine
{
  auto Engine::add( World& ) -> void
  {
  }

  auto Engine::setActiveWorld( World& ) -> void
  {
  }

  auto Engine::run( GameInterface& game ) -> void
  {
    m_game = &game;
    m_terminationRequested = false;
    m_paused = false;
    m_previousTime = -1.0;
    m_accumulator = 0.0;
    m_game->initialize( *this );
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
      m_game->update( tickTime / 1000.0, m_eventQueue );
      m_accumulator -= tickTime;
    }

    if ( m_terminationRequested )
    {
      shutdown();
      return false;
    }

    return true;
  }

  auto Engine::shutdown() -> void
  {
    if ( m_game != nullptr )
    {
      m_game->terminate();
      m_game = nullptr;
    }
    Platform::terminate();
  }
}  // namespace engine
