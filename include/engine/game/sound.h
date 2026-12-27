#pragma once

#include <span>
#include <vector>

#include "engine/game/asset_id.h"

namespace engine::game
{
  // Encoded audio is shared by effects, loops and music. Decoding belongs
  // to the playback backend.
  class Sound
  {
  public:
    using Data = std::vector< char >;

    Sound( AssetId id, Data encodedBytes );
    Sound( const Sound& ) = delete;
    Sound( Sound&& ) = delete;
    auto operator=( const Sound& ) -> Sound& = delete;
    auto operator=( Sound&& ) -> Sound& = delete;

    [[nodiscard]] auto id() const -> AssetId;
    [[nodiscard]] auto encodedBytes() const -> std::span< const char >;

  private:
    AssetId m_id;
    Data m_encodedBytes;
  };
}  // namespace engine::game
