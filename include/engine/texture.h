#pragma once

#include <cstdint>
#include <vector>

namespace engine
{
  using TextureId = std::uint64_t;

  class Texture
  {
  public:
    Texture( std::uint32_t width, std::uint32_t height,
             std::vector< std::uint8_t > pixels );

    ~Texture() = default;

    Texture( const Texture& ) = delete;
    auto operator=( const Texture& ) -> Texture& = delete;
    Texture( Texture&& ) = delete;
    auto operator=( Texture&& ) -> Texture& = delete;

    [[nodiscard]] auto id() const -> TextureId;
    [[nodiscard]] auto width() const -> std::uint32_t;
    [[nodiscard]] auto height() const -> std::uint32_t;
    // RGBA8, top-to-bottom rows, four bytes per pixel.
    [[nodiscard]] auto pixels() const
        -> const std::vector< std::uint8_t >&;

  private:
    const TextureId m_id;
    std::uint32_t m_width;
    std::uint32_t m_height;
    std::vector< std::uint8_t > m_pixels;
  };
}  // namespace engine
