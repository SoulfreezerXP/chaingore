#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace engine
{
using TextureID = std::size_t;
struct Texture
{
  TextureID id{};
  std::string name;
  std::size_t width{};
  std::size_t height{};
  // RGBA8, top-to-bottom rows; no backend handles.
  std::vector<std::uint8_t> pixels;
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
