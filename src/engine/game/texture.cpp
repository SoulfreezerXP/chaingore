#include "engine/game/texture.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace engine::game
{
  Texture::Texture( std::string id, Data data )
      : m_id{ std::move( id ) }, m_data{ std::move( data ) }
  {
    constexpr std::size_t bytesPerPixel{ 4 };
    const auto pixelCount = static_cast< std::uint64_t >( m_data.m_width ) *
                            m_data.m_height;
    const auto size = m_data.m_pixels.size();

    if ( pixelCount == 0 || size % bytesPerPixel != 0 ||
         size / bytesPerPixel != pixelCount )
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
    return m_data.m_width;
  }

  auto Texture::height() const -> std::uint32_t
  {
    return m_data.m_height;
  }

  auto Texture::pixels() const -> const std::vector< std::uint8_t >&
  {
    return m_data.m_pixels;
  }
}  // namespace engine::game
