#pragma once

#include "engine/game/asset_id.h"

namespace engine::game
{
  class SoundEngineInterface
  {
  public:
    // The caller keeps the sound asset alive. Preloading starts asynchronous
    // effect decoding. Playback also works without an explicit preload.
    virtual auto preload( AssetId soundId ) -> void = 0;
    // Effects may overlap.
    virtual auto play( AssetId soundId ) -> void = 0;
    // At most one loop per sound. Repeated starts keep playback position.
    virtual auto startLoop( AssetId soundId ) -> void = 0;
    virtual auto stopLoop( AssetId soundId ) -> void = 0;
    // Replace the single looping music track.
    virtual auto playMusic( AssetId soundId ) -> void = 0;

  protected:
    virtual ~SoundEngineInterface() = default;
  };
}  // namespace engine::game
