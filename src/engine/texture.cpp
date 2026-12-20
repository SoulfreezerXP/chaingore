#include "engine/texture.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace engine
{
  namespace
  {
    auto nextTextureId() -> TextureId
    {
      static TextureId nextId{ 1 };
      return nextId++;
    }
  }  // namespace

  Texture::Texture( std::uint32_t width, std::uint32_t height,
                    std::vector< std::uint8_t > pixels )
      : m_id{ nextTextureId() },
        m_width{ width },
        m_height{ height },
        m_pixels{ std::move( pixels ) }
  {
  }

  auto Texture::id() const -> TextureId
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
}  // namespace engine
