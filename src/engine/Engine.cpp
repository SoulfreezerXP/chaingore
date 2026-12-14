#include "engine/Engine.h"

#include <algorithm>

#include "engine/GameInterface.h"
#include "engine/platform/Platform.h"

namespace engine
{
auto Engine::run( GameInterface& game ) -> void
{
  m_game = &game;
  m_game->initialize( *this );

  Platform::run(
      []( double time, void* data ) -> bool
      {
        return static_cast<Engine*>( data )->loop( time );
      },
      *this, m_eventQueue );
}

auto Engine::terminate() -> void
{
  m_terminationRequested = true;
}

auto Engine::setPaused( bool paused ) -> void
{
  m_paused = paused;
  m_previousTime = -1.0;
}

auto Engine::loop( double time ) -> bool
{
  if ( m_paused && !m_terminationRequested )
  {
    return true;
  }

  constexpr double tickTime = 20.0;
  constexpr double maxFrameTime = 100.0;
  if ( m_previousTime >= 0.0 )
  {
    m_accumulator += std::min( time - m_previousTime, maxFrameTime );
  }
  m_previousTime = time;

  while ( m_accumulator >= tickTime && !m_terminationRequested )
  {
    m_eventQueue.beginTick();
    m_game->update( tickTime / 1000.0, m_eventQueue );
    m_accumulator -= tickTime;
  }

  if ( !m_terminationRequested )
  {
    m_game->draw( m_renderQueue );
  }

  if ( m_terminationRequested )
  {
    m_game->terminate();
    Platform::terminate();
    return false;
  }

  return true;
}
}  // namespace engine
