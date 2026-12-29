#pragma once

#include "engine/game/asset_id.h"
#include "engine/game/sound_engine_interface.h"

namespace engine::game
{
  class AssetReaderInterface;
}

namespace engine::tools
{
  class SoundEngine final : public game::SoundEngineInterface
  {
  public:
    explicit SoundEngine( const game::AssetReaderInterface& assetReader );
    ~SoundEngine() override = default;
    SoundEngine( const SoundEngine& ) = delete;
    auto operator=( const SoundEngine& ) -> SoundEngine& = delete;
    SoundEngine( SoundEngine&& ) = delete;
    auto operator=( SoundEngine&& ) -> SoundEngine& = delete;

    auto preload( game::AssetId soundId ) -> void override;
    auto play( game::AssetId soundId ) -> void override;
    auto startLoop( game::AssetId soundId ) -> void override;
    auto stopLoop( game::AssetId soundId ) -> void override;
    auto playMusic( game::AssetId soundId, float fadeSeconds = 0.F,
                    float startSeconds = 0.F ) -> void override;
    auto stopMusic( float fadeSeconds = 0.F ) -> void override;
    auto duckMusic( float gain, float recoverySeconds, float holdSeconds = 0.F )
        -> void override;

    auto setPaused( bool paused ) -> void;
    auto releaseSound( game::AssetId soundId ) -> void;

  private:
    const game::AssetReaderInterface& m_assetReader;
  };
}  // namespace engine::tools
