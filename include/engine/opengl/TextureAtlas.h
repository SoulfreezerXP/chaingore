#pragma once

#include <GLES3/gl3.h>

#include <array>
#include <cstddef>
#include <glm/vec4.hpp>
#include <vector>

#include "engine/TextureStore.h"

namespace engine
{
// OpenGL-only storage. Virtual TextureIDs never encode GPU placement.
class TextureAtlas
{
public:
  struct Region
  {
    GLuint handle{};
    GLint layer{};
    glm::vec4 region{};
  };

  explicit TextureAtlas( const TextureStore& textures ) : m_textureStore( textures )
  {
  }

  TextureAtlas( const TextureAtlas& ) = delete;
  auto operator=( const TextureAtlas& ) -> TextureAtlas& = delete;
  TextureAtlas( TextureAtlas&& ) = delete;
  auto operator=( TextureAtlas&& ) -> TextureAtlas& = delete;

  auto initialize() -> void;
  auto terminate() -> void;
  [[nodiscard]] auto resolve( TextureID id ) -> Region;
  auto generateMipmaps() -> void;
  // Only this atlas binds GL_TEXTURE_2D_ARRAY. The shadow map has its
  // own GL_TEXTURE_2D binding and does not invalidate these slots.
  auto bind( GLenum unit, GLuint handle ) -> void;
  [[nodiscard]] auto uploads() const -> std::size_t { return m_textureUploads; }
  [[nodiscard]] auto pageCount() const -> std::size_t { return m_texturePages.size(); }
  [[nodiscard]] auto binds() const -> std::size_t { return m_binds; }

private:
  struct TexturePage
  {
    GLuint handle{};
    GLint layer{};
    int width{}, height{};
    int x{}, y{}, row{};
  };

  auto bindForUpload( GLuint handle ) -> void;
  const TextureStore& m_textureStore;
  std::vector<Region> m_gpuTextures;
  std::vector<TexturePage> m_texturePages;
  GLuint m_tiles{};
  GLuint m_fallbackTexture{};
  GLint m_nextLayer{};
  bool m_dirty{};
  std::size_t m_textureUploads{};
  std::size_t m_binds{};
  // Units used by the current backend (0..10). Unit 2 is the shadow map.
  std::array<GLuint, 11> m_bound{};
};
}  // namespace engine
