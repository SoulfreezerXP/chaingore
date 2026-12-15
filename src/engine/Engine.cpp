#include "engine/Engine.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <span>
#include <utility>

#include "engine/ActionQueue.h"
#include "engine/EventQueue.h"
#include "engine/GameInterface.h"
#include "engine/GameObject.h"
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

auto Engine::addGameObject( std::unique_ptr<GameObject> object ) -> void
{
  object->initialize();
  object->savePreviousPosition();
  m_gameObjects.push_back( std::move( object ) );
}

auto Engine::addCommand( Command command ) -> void
{
  m_actionQueue.push( command );
}

auto Engine::prepareResources( std::span<const FrameID> frameIds ) -> bool
{
  return m_renderer->prepareResources( frameIds );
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
  double discardedMs=0.0;
  if ( m_previousTime >= 0.0 )
  {
    const auto elapsed=std::max(time-m_previousTime,0.0);
    discardedMs=std::max(elapsed-maxFrameTime,0.0);
    m_accumulator+=std::min(elapsed,maxFrameTime);
  }
  m_previousTime = time;

  while ( m_accumulator >= tickTime && !m_terminationRequested )
  {
    m_inputProcessor.process( m_inputQueue, m_eventQueue );
    m_eventQueue.swapQueues();
    m_game->update( tickTime / 1000.0, m_eventQueue );

    while ( !m_actionQueue.empty() && !m_terminationRequested )
    {
      const auto& command = m_actionQueue.front();
      for ( const auto& object : m_gameObjects )
      {
        if ( object->getId() == command.objectId )
        {
          object->addCommand( command );
          break;
        }
      }
      m_actionQueue.pop();
    }

    if ( !m_terminationRequested )
    {
      for ( const auto& object : m_gameObjects )
      {
        object->savePreviousPosition();
        object->update( tickTime / 1000.0 );
      }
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
  for ( const auto& object : m_gameObjects )
  {
    object->draw( m_renderQueue, alpha );
  }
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
  m_gameObjects.clear();
  m_renderer->terminate();
  Platform::terminate();
}
}  // namespace engine
