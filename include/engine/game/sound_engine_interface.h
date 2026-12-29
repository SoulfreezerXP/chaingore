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
    // Replace the looping track immediately or crossfade on playback.
    // The start offset applies only to initial playback. Loops use the full
    // track.
    virtual auto playMusic( AssetId soundId, float fadeSeconds = 0.F,
                            float startSeconds = 0.F ) -> void = 0;
    // Stop playback permanently, optionally fading out first.
    virtual auto stopMusic( float fadeSeconds = 0.F ) -> void = 0;
    // Lower music gain to [0,1], optionally hold, then recover to unity.
    // A new request restarts the envelope from the current gain.
    virtual auto duckMusic( float gain, float recoverySeconds,
                            float holdSeconds = 0.F ) -> void = 0;

  protected:
    virtual ~SoundEngineInterface() = default;
  };
}  // namespace engine::game
