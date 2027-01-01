#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "combat.h"
#include "level_definition.h"
#include "trigger_context.h"

namespace engine::game
{
  class AssetManagerInterface;
  class Sound;
  class SoundEngineInterface;
}  // namespace engine::game

namespace chaingore
{
  class GameLevel;

  class Soundscape
  {
  public:
    Soundscape( engine::game::AssetManagerInterface& assets,
                engine::game::SoundEngineInterface& output,
                const LevelDefinition& definition );
    Soundscape( const Soundscape& ) = delete;
    auto operator=( const Soundscape& ) -> Soundscape& = delete;
    auto bindActors( const GameLevel& level ) -> void;
    auto start() -> void;
    auto play( const Feedback& feedback, bool running ) -> void;
    auto defeat() -> void;
    auto inventory( bool opened ) -> void;
    auto stop() -> void;

  private:
    using Clip = std::shared_ptr< const engine::game::Sound >;
    struct Mix
    {
      std::vector< Clip > m_layers;
      std::uint64_t m_lastTick{};
    };
    using Sounds = std::map< SoundAction, Mix >;

    auto playAction( SoundAction action, EntityId actor ) -> void;
    engine::game::SoundEngineInterface& m_output;
    Clip m_music, m_engine;
    Sounds m_common;
    std::map< std::string, Sounds > m_overrides;
    std::map< EntityId, Sounds* > m_actors;
    std::uint64_t m_tick{};
    bool m_running{};
  };
}  // namespace chaingore
