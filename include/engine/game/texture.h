#pragma once

#include <cstdint>
#include <string>
#include <vector>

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

    [[nodiscard]] auto id() const -> const std::string&;
    [[nodiscard]] auto width() const -> std::uint32_t;
    [[nodiscard]] auto height() const -> std::uint32_t;
    [[nodiscard]] auto pixels() const -> const std::vector< std::uint8_t >&;

  private:
    friend class tools::AssetManager;
    Texture( std::string id, Data data );

    std::string m_id;
    Data m_data;
  };
}  // namespace engine::game
