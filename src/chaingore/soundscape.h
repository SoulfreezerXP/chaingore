#pragma once

#include <memory>

#include "combat.h"
namespace engine::game
{
  class AssetManagerInterface;
  class Sound;
  class SoundEngineInterface;
}  // namespace engine::game
namespace chaingore
{
  class Soundscape
  {
  public:
    Soundscape( engine::game::AssetManagerInterface& assets,
                engine::game::SoundEngineInterface& output );
    auto start() -> void;
    auto play( const Feedback& feedback, bool running ) -> void;
    auto defeat() -> void;
    auto inventory( bool opened ) -> void;
    auto stop() -> void;

  private:
    using Clip = std::shared_ptr< const engine::game::Sound >;
    engine::game::SoundEngineInterface& m_output;
    Clip m_music, m_contact, m_engine, m_swing, m_block, m_bones, m_hit,
        m_splatter, m_pickup, m_ravens, m_wood, m_impact, m_crash, m_glass,
        m_open, m_close, m_defeat;
    bool m_running{};
  };
}  // namespace chaingore
