#pragma once

#include <string_view>

namespace engine::game
{
  class SoundManagerInterface
  {
  public:
    // IDs omit the sounds directory and extension. Effects may overlap.
    virtual auto preload( std::string_view id ) -> void = 0;
    virtual auto play( std::string_view id ) -> void = 0;
    // At most one loop per ID. Repeated starts keep playback position.
    virtual auto startLoop( std::string_view id ) -> void = 0;
    virtual auto stopLoop( std::string_view id ) -> void = 0;
    // Replace the single looping music track.
    virtual auto playMusic( std::string_view id ) -> void = 0;

  protected:
    virtual ~SoundManagerInterface() = default;
  };
}  // namespace engine::game
