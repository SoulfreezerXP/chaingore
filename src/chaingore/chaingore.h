#pragma once

#include "engine/game/game_interface.h"
#include "engine/game_ext/trigger_message.h"
#include "engine/game_ext/world.h"
#include "player_controls.h"

namespace chaingore
{
  class ChainGore final : public engine::game::GameInterface
  {
  public:
    auto initialize( engine::game::EngineToolsInterface& tools )
        -> void override;
    auto update( engine::game::EngineToolsInterface& tools, double deltaTime,
                 engine::game::EventReaderInterface& events ) -> void override;
    auto draw( const engine::game::EngineToolsInterface& tools,
               engine::game::RenderSubmissionInterface& renderer ) const
        -> void override;
    auto terminate() -> void override;

  private:
    PlayerControls m_controls;
    // The player and camera borrow this input for the lifetime of the world.
    PlayerInput m_playerInput;
    engine::game_ext::World m_world;
    engine::game_ext::EntityId m_playerId{};
  };
}  // namespace chaingore
