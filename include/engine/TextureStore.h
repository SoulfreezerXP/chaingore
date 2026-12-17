#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace engine
{
using TextureID = std::size_t;
// Immutable CPU resource. The virtual ID identifies pixels, never a GPU handle.
class Texture
{
public:
  Texture( TextureID id, std::string name, std::size_t width,
           std::size_t height, std::vector<std::uint8_t> pixels )
      : m_id( id ), m_name( std::move( name ) ), m_width( width ),
        m_height( height ), m_pixels( std::move( pixels ) )
  {
  }

  [[nodiscard]] auto id() const -> TextureID { return m_id; }
  [[nodiscard]] auto name() const -> const std::string& { return m_name; }
  [[nodiscard]] auto width() const -> std::size_t { return m_width; }
  [[nodiscard]] auto height() const -> std::size_t { return m_height; }
  // RGBA8, top-to-bottom rows; no backend handles.
  [[nodiscard]] auto pixels() const -> const std::vector<std::uint8_t>&
  {
    return m_pixels;
  }

private:
  TextureID m_id;
  std::string m_name;
  std::size_t m_width;
  std::size_t m_height;
  std::vector<std::uint8_t> m_pixels;
};
using TextureRef = std::shared_ptr<const Texture>;

class TextureStore
{
public:
  [[nodiscard]] auto find( const std::string& key ) const -> TextureRef;
  [[nodiscard]] auto get( TextureID id ) const -> TextureRef;
  [[nodiscard]] auto decodePNG( const std::string& key,
                                std::span<const std::uint8_t> bytes )
      -> TextureRef;
  [[nodiscard]] auto loadPNG( const std::string& path ) -> TextureRef;
  [[nodiscard]] auto loadShared( const std::string& directory ) -> bool;
  [[nodiscard]] auto add( std::string name, std::size_t width,
                          std::size_t height, std::vector<std::uint8_t> pixels )
      -> TextureRef;

private:
  std::map<std::string, TextureID> m_ids;
  std::vector<TextureRef> m_textures;
};
}  // namespace engine
