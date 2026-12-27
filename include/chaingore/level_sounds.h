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

    auto playMusic() const -> void;
    auto startChainsawIdle() const -> void;
    auto stopChainsawIdle() const -> void;
    auto playChainsawSwing() const -> void;
    auto playStoneImpact() const -> void;
    auto playSawContact() const -> void;
    auto playWallBreak() const -> void;

  private:
    engine::game::SoundEngineInterface& m_soundEngine;
    std::shared_ptr< const engine::game::Sound > m_music;
    std::shared_ptr< const engine::game::Sound > m_chainsawIdle;
    std::shared_ptr< const engine::game::Sound > m_chainsawSwing;
    std::shared_ptr< const engine::game::Sound > m_stoneImpact;
    std::shared_ptr< const engine::game::Sound > m_sawContact;
    std::shared_ptr< const engine::game::Sound > m_wallBreak;
  };
}  // namespace chaingore
