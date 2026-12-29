#pragma once

#include <memory>

namespace engine::game
{
  class AssetManagerInterface;
  class Sound;
  class SoundEngineInterface;
}  // namespace engine::game

namespace chaingore
{
  // Keep the level's sound assets alive between playback requests.
  class LevelSounds
  {
  public:
    LevelSounds( engine::game::AssetManagerInterface& assetManager,
                 engine::game::SoundEngineInterface& soundEngine );

    auto playInventory( bool opening ) const -> void;
    auto playPickup() const -> void;
    auto playDefeat() const -> void;
    auto playGuardImpact() const -> void;
    auto playWound() const -> void;
    auto playGlassBreak() const -> void;
    auto playRavens() const -> void;
    auto playLevelMusic() const -> void;
    auto playFleshContact() const -> void;
    auto startChainsawIdle() const -> void;
    auto stopChainsawIdle() const -> void;
    auto playChainsawSwing() const -> void;
    auto playStoneImpact() const -> void;
    auto playSawContact() const -> void;
    auto playWallBreak() const -> void;

  private:
    engine::game::SoundEngineInterface& m_soundEngine;
    std::shared_ptr< const engine::game::Sound > m_levelMusic;
    std::shared_ptr< const engine::game::Sound > m_packOpen;
    std::shared_ptr< const engine::game::Sound > m_packClose;
    std::shared_ptr< const engine::game::Sound > m_pickup;
    std::shared_ptr< const engine::game::Sound > m_defeat;
    std::shared_ptr< const engine::game::Sound > m_guardImpact;
    std::shared_ptr< const engine::game::Sound > m_contactRev;
    std::shared_ptr< const engine::game::Sound > m_goreContact;
    std::shared_ptr< const engine::game::Sound > m_goreBones;
    std::shared_ptr< const engine::game::Sound > m_goreSplatter;
    std::shared_ptr< const engine::game::Sound > m_chainsawIdle;
    std::shared_ptr< const engine::game::Sound > m_chainsawSwing;
    std::shared_ptr< const engine::game::Sound > m_stoneImpact;
    std::shared_ptr< const engine::game::Sound > m_sawContact;
    std::shared_ptr< const engine::game::Sound > m_wallBreak;
    std::shared_ptr< const engine::game::Sound > m_glassBreak;
    std::shared_ptr< const engine::game::Sound > m_ravens;
  };
}  // namespace chaingore
