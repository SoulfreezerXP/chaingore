#include "chaingore.h"

#include <utility>

#include "engine/game/engine_tools_interface.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game_ext/level.h"
#include "level_demo.h"

namespace chaingore
{
  auto ChainGore::initialize( engine::game::EngineToolsInterface& tools )
      -> void
  {
    engine::game_ext::Level level;
    m_playerId = buildDemoLevel( level, tools.assetManager(), m_playerInput );
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
    tools.setMouseMode( engine::game::MouseMode::Relative );
  }

  auto ChainGore::update( engine::game::EngineToolsInterface&, double deltaTime,
                          engine::game::EventReaderInterface& events ) -> void
  {
    m_playerInput = m_controls.read( events, deltaTime );
    m_world.update( deltaTime );
  }

  auto ChainGore::draw(
      const engine::game::EngineToolsInterface&,
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    const auto& player = m_world.activeLevel().state( m_playerId );
    renderer.setCollisionDebugRange( player.m_transform.m_position, 12.F );
    m_world.draw( renderer );
  }

  auto ChainGore::terminate() -> void
  {
  }
}  // namespace chaingore
