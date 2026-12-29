#pragma once

#include <glm/ext/vector_float2.hpp>

#include "../tools/input_processor.h"
#include "engine/game/asset_id.h"
#include "engine/game/event.h"

namespace engine::game
{
  class Sound;
}

namespace engine
{
  class Engine;
}

namespace engine::platform
{
  class Platform
  {
  public:
    static auto run( Engine& engine, tools::InputQueue& inputQueue ) -> void;
    static auto pollGamepad( tools::InputQueue& inputQueue ) -> void;
    static auto setMouseMode( game::MouseMode mode ) -> void;
    static auto requestFullscreen() -> void;
    static auto preloadSound( const game::Sound& sound ) -> void;
    static auto playSound( const game::Sound& sound ) -> void;
    static auto startSoundLoop( const game::Sound& sound ) -> void;
    static auto stopSoundLoop( game::AssetId soundId ) -> void;
    static auto playMusic( const game::Sound& sound, float fadeSeconds,
                           float startSeconds ) -> void;
    static auto stopMusic( float fadeSeconds ) -> void;
    static auto duckMusic( float gain, float recoverySeconds,
                           float holdSeconds ) -> void;
    static auto releaseSound( game::AssetId soundId ) -> void;
    static auto pauseSounds( bool paused ) -> void;
    static auto terminate() -> void;
    [[nodiscard]] static auto time() -> double;
    [[nodiscard]] static auto viewportDimensions() -> glm::vec2;

  private:
    static auto onFrame( double, void* data ) -> bool;
  };
}  // namespace engine::platform
