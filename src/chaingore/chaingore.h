#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "engine/game/game_interface.h"
#include "game_level.h"
#include "hud.h"
#include "level_definition.h"
#include "player_controls.h"
#include "soundscape.h"
#include "start_screen.h"

namespace chaingore
{
  class ChainGore final : public engine::game::GameInterface
  {
  public:
    explicit ChainGore( std::string levelFolder )
        : m_levelFolder{ std::move( levelFolder ) }
    {
    }
    auto initialize( engine::game::EngineToolsInterface& tools )
        -> void override;
    auto update( engine::game::EngineToolsInterface& tools, double dt,
                 engine::game::EventReaderInterface& events ) -> void override;
    auto draw( const engine::game::EngineToolsInterface& tools,
               engine::game::DrawInterface& renderer ) const -> void override;
    auto terminate() -> void override;

  private:
    enum class LoadStage : std::uint8_t
    {
      Idle,
      MenuFade,
      Sound,
      Interface,
      Level,
      SceneFade
    };
    auto advanceLoading( engine::game::EngineToolsInterface& tools, float dt )
        -> void;
    auto play( double dt, PlayerInput input, float aspect ) -> void;

    std::string m_levelFolder;
    LevelDefinition m_definition;
    PlayerControls m_controls;
    Screen m_screen{ Screen::Play };
    LoadStage m_loadStage{ LoadStage::Idle };
    float m_fadeTime{};
    bool m_usingPad{};
    std::unique_ptr< StartScreen > m_title;
    Remains m_lost;
    float m_deathTime{};
    std::unique_ptr< GameLevel > m_level;
    std::unique_ptr< Hud > m_hud;
    std::unique_ptr< Soundscape > m_audio;
  };
}  // namespace chaingore
