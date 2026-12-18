#include "engine/Engine.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <glm/ext/vector_float3.hpp>
#include <vector>
#include <iostream>
#include <memory>
#include <utility>

#include "engine/Camera3D.h"
#include "engine/CollisionHandler.h"
#include "engine/ObjectId.h"
#include "engine/EventQueue.h"
#include "engine/GameLevel.h"
#include "engine/GameObject.h"
#include "engine/Model3D.h"
#include "engine/GameInterface.h"
#include "engine/RenderQueue.h"
#include "engine/Renderer.h"
#include "engine/platform/Platform.h"
#include "GameLevelRuntime.h"

namespace engine
{
Engine::Engine( std::unique_ptr<Renderer> renderer )
    : m_renderer( std::move( renderer ) )
{
}

Engine::~Engine() = default;

auto Engine::activateLevel( std::shared_ptr<GameLevel> level ) -> bool
{
  if ( !level ) return false;
  if ( m_gameLevelRuntime && m_gameLevelRuntime->level() == level.get() ) return true;
  if ( !GameLevelRuntime::available( *level ) ) return false;
  deactivateLevel();
  m_gameLevelRuntime = std::make_unique<GameLevelRuntime>( std::move( level ) );
  return true;
}

auto Engine::deactivateLevel() -> void
{
  m_renderQueue.clear();
  m_gameLevelRuntime.reset();
}

auto Engine::moveObject( GameObject& object, glm::vec3 displacement ) -> MovementResult
{
  return m_gameLevelRuntime ? m_gameLevelRuntime->moveObject( object, displacement ) : MovementResult{};
}

auto Engine::findFreePosition( GameObject& object, glm::vec3 step, int attempts ) -> bool
{
  return m_gameLevelRuntime && m_gameLevelRuntime->findFreePosition( object, step, attempts );
}

auto Engine::damageSurfaces() -> CollisionView
{
  return m_gameLevelRuntime ? m_gameLevelRuntime->damageSurfaces() : CollisionView{};
}

auto Engine::damageContacts( const CompoundCollider& probe, glm::vec3 target )
    -> std::vector<CollisionHit>
{
  auto surfaces = damageSurfaces();
  auto hits = surfaces.cast( probe, target ).contacts;
  const auto initial = surfaces.overlap( probe );
  hits.insert( hits.end(), initial.begin(), initial.end() );
  return hits;
}

auto Engine::activeObjects( const Camera3D& camera ) -> std::vector<ObjectId>
{
  if ( !m_gameLevelRuntime ) return {};
  return m_gameLevelRuntime->activeObjects( camera, aspectRatio() );
}

auto Engine::submitLevel( RenderQueue& queue, const std::function<void( const GameObject& )>& submit )
    -> SceneCounts
{
  if ( !m_gameLevelRuntime ) return {};
  return m_gameLevelRuntime->submitLevel( queue, submit );
}

auto Engine::submitLevelLights( RenderQueue& queue ) -> std::size_t
{
  if ( !m_gameLevelRuntime ) return 0;
  return m_gameLevelRuntime->submitLights( queue );
}

auto Engine::submitCollisionDebug( RenderQueue& queue, ObjectId contact, MaterialID material ) -> void
{
  if ( m_gameLevelRuntime ) m_gameLevelRuntime->submitCollisionDebug( queue, contact, material );
}

auto Engine::run( GameInterface& game ) -> void
{
  std::cout << "[startup] WebGL context creation begins\n" << std::flush;
  if ( !Platform::initialize() )
  {
    std::cerr << "Cannot initialize platform\n";
    return;
  }
  std::cout << "[startup] WebGL context ready; renderer initialization begins\n" << std::flush;
  if ( !m_renderer->initialize() )
  {
    std::cerr << "Cannot initialize renderer\n";
    shutdown();
    return;
  }

  std::cout << "[startup] Renderer initialized; game level initialization begins\n" << std::flush;
  m_firstFrame = true;
  m_game = &game;
  m_game->initialize( *this );
  if ( m_terminationRequested )
  {
    shutdown();
    return;
  }

  std::cout << "[startup] Level initialized; starting frame loop\n" << std::flush;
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
  if ( m_firstFrame )
    std::cout << "[startup] First scene submission begins\n" << std::flush;
  m_game->draw( m_renderQueue );
  if ( m_firstFrame )
    std::cout << "[startup] First renderer call begins\n" << std::flush;
  m_renderer->render( m_renderQueue );
  if ( m_firstFrame )
  {
    std::cout << "[startup] First renderer call returned\n" << std::flush;
    m_firstFrame = false;
  }
  return { .running = true, .ticks = ticks, .discardedMs = discardedMs };
}

auto Engine::shutdown() -> void
{
  if ( m_game != nullptr )
  {
    m_game->terminate();
    m_game = nullptr;
  }
  deactivateLevel();
  m_renderer->terminate();
  Platform::terminate();
}
}  // namespace engine
