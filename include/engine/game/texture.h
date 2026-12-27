#pragma once

#include <cstdint>
#include <vector>

#include "engine/game/asset_id.h"

namespace engine::tools
{
  class AssetManager;
}

namespace engine::game
{
  class Texture
  {
  public:
    // RGBA8 pixels in row-major order, starting at the top-left corner.
    struct Data
    {
      std::uint32_t m_width{};
      std::uint32_t m_height{};
      std::vector< std::uint8_t > m_pixels;
    };

    Texture( const Texture& ) = delete;
    Texture( Texture&& ) = delete;
    auto operator=( const Texture& ) -> Texture& = delete;
    auto operator=( Texture&& ) -> Texture& = delete;

    [[nodiscard]] auto id() const -> AssetId;
    [[nodiscard]] auto width() const -> std::uint32_t;
    [[nodiscard]] auto height() const -> std::uint32_t;

  private:
    friend class tools::AssetManager;
    Texture( AssetId id, Data data );

    AssetId m_id;
    Data m_data;
  };
}  // namespace engine::game
