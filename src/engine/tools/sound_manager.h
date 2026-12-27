#pragma once

#include <string_view>

#include "engine/game/sound_manager_interface.h"

namespace engine::tools
{
  class AssetManager;

  class SoundManager final : public game::SoundManagerInterface
  {
  public:
    explicit SoundManager( const AssetManager& assetManager );
    ~SoundManager() override = default;
    SoundManager( const SoundManager& ) = delete;
    auto operator=( const SoundManager& ) -> SoundManager& = delete;
    SoundManager( SoundManager&& ) = delete;
    auto operator=( SoundManager&& ) -> SoundManager& = delete;

    auto preload( std::string_view name ) -> void override;
    auto play( std::string_view name ) -> void override;
    auto startLoop( std::string_view name ) -> void override;
    auto stopLoop( std::string_view name ) -> void override;
    auto playMusic( std::string_view name ) -> void override;

  private:
    const AssetManager& m_assetManager;
  };
}  // namespace engine::tools
