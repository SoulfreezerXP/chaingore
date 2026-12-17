#include "engine/Engine.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <utility>

#include "engine/EventQueue.h"
#include "engine/GameInterface.h"
#include "engine/RenderQueue.h"
#include "engine/Renderer.h"
#include "engine/platform/Platform.h"

namespace engine
{
Engine::Engine( std::unique_ptr<Renderer> renderer )
    : m_renderer( std::move( renderer ) )
{
}

auto Engine::run( GameInterface& game ) -> void
{
  if ( !Platform::initialize() )
  {
    std::cerr << "Cannot initialize platform\n";
    return;
  }
  if ( !m_renderer->initialize() )
  {
    std::cerr << "Cannot initialize renderer\n";
    shutdown();
    return;
  }

  m_game = &game;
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
    m_inputQueue.push( { .key = Key::ReleaseAll } );
  }
}

auto Engine::loop( double time ) -> FrameResult
{
  int ticks = 0;
  if ( m_paused && !m_terminationRequested )
  {
    return { .running = true, .ticks = ticks };
  }

  constexpr double tickTime = 1000.0 / 50.0;
  constexpr double maxFrameTime = 100.0;
  double discardedMs = 0.0;
  if ( m_previousTime >= 0.0 )
  {
    const auto elapsed = std::max( time - m_previousTime, 0.0 );
    discardedMs = std::max( elapsed - maxFrameTime, 0.0 );
    m_accumulator += std::min( elapsed, maxFrameTime );
  }
  m_previousTime = time;

  while ( m_accumulator >= tickTime && !m_terminationRequested )
  {
    m_inputProcessor.process( m_inputQueue, m_eventQueue );
    m_eventQueue.swapQueues();
    m_game->update( tickTime / 1000.0, m_eventQueue );

    if ( !m_terminationRequested )
    {
      ++ticks;
    }
    m_accumulator -= tickTime;
  }

  if ( m_terminationRequested )
  {
    shutdown();
    return { .running = false, .ticks = ticks };
  }

  m_renderQueue.clear();
  const auto alpha = m_accumulator / tickTime;
  m_renderQueue.setAlpha( static_cast<float>( alpha ) );
  m_game->draw( m_renderQueue );
  m_renderer->render( m_renderQueue );
  return { .running = true, .ticks = ticks, .discardedMs = discardedMs };
}

auto Engine::shutdown() -> void
{
  if ( m_game != nullptr )
  {
    m_game->terminate();
    m_game = nullptr;
  }
  m_renderer->terminate();
  Platform::terminate();
}
}  // namespace engine
