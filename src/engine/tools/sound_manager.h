#pragma once

#include <string_view>

#include "engine/game/sound_manager_interface.h"

namespace engine
{
  class Engine;
}

namespace engine::tools
{
  class AssetLoader;

  class SoundManager final : public game::SoundManagerInterface
  {
  public:
    SoundManager( const SoundManager& ) = delete;
    auto operator=( const SoundManager& ) -> SoundManager& = delete;
    SoundManager( SoundManager&& ) = delete;
    auto operator=( SoundManager&& ) -> SoundManager& = delete;

    auto preload( std::string_view id ) -> void override;
    auto play( std::string_view id ) -> void override;
    auto startLoop( std::string_view id ) -> void override;
    auto stopLoop( std::string_view id ) -> void override;
    auto playMusic( std::string_view id ) -> void override;

  private:
    friend class engine::Engine;
    explicit SoundManager( const AssetLoader& loader );
    ~SoundManager() override = default;

    const AssetLoader& m_loader;
  };
}  // namespace engine::tools
