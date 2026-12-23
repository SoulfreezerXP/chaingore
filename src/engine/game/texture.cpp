#include "engine/game/texture.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace engine::game
{
  Texture::Texture( std::string id, std::uint32_t width, std::uint32_t height,
                    std::vector< std::uint8_t > pixels )
      : m_id{ std::move( id ) },
        m_width{ width },
        m_height{ height },
        m_pixels{ std::move( pixels ) }
  {
    constexpr std::size_t bytesPerPixel{ 4 };
    const auto pixelCount = static_cast< std::uint64_t >( width ) * height;

    if ( width == 0 || height == 0 || m_pixels.size() % bytesPerPixel != 0 ||
         m_pixels.size() / bytesPerPixel != pixelCount )
    {
      throw std::invalid_argument(
          "Invalid RGBA8 texture dimensions or pixel data" );
    }
  }

  auto Texture::id() const -> const std::string&
  {
    return m_id;
  }

  auto Texture::width() const -> std::uint32_t
  {
    return m_width;
  }

  auto Texture::height() const -> std::uint32_t
  {
    return m_height;
  }

  auto Texture::pixels() const -> const std::vector< std::uint8_t >&
  {
    return m_pixels;
  }
}  // namespace engine::game
