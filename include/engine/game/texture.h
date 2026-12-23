#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace engine::game
{
  class Texture
  {
  public:
    // RGBA8 pixels in row-major order, starting at the top-left corner.
    Texture( std::string id, std::uint32_t width, std::uint32_t height,
             std::vector< std::uint8_t > pixels );

    Texture( const Texture& ) = default;
    Texture( Texture&& ) noexcept = default;
    auto operator=( const Texture& ) -> Texture& = delete;
    auto operator=( Texture&& ) -> Texture& = delete;

    [[nodiscard]] auto id() const -> const std::string&;
    [[nodiscard]] auto width() const -> std::uint32_t;
    [[nodiscard]] auto height() const -> std::uint32_t;
    [[nodiscard]] auto pixels() const -> const std::vector< std::uint8_t >&;

  private:
    std::string m_id;
    std::uint32_t m_width;
    std::uint32_t m_height;
    std::vector< std::uint8_t > m_pixels;
  };
}  // namespace engine::game
