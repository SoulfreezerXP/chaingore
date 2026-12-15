#pragma once

#include <GLES3/gl3.h>

#include <functional>
#include <glm/vec4.hpp>
#include <map>
#include <span>
#include <string>

#include "engine/RenderQueue.h"

namespace engine
{
struct TextureReference
{
  GLuint textureId{};
  GLint layer{};
  glm::vec4 region{};
};

struct FrameTextures
{
  TextureReference spriteTexture;
};

class TextureAtlas
{
public:
  TextureAtlas() = default;
  ~TextureAtlas();
  TextureAtlas( const TextureAtlas& ) = delete;
  auto operator=( const TextureAtlas& ) -> TextureAtlas& = delete;

  auto prepareResources( std::span<const FrameID> frameIds ) -> bool;
  [[nodiscard]] auto getFrameTextures( FrameID frameId ) const
      -> const FrameTextures*;
  auto clear() -> void;

private:
  GLuint m_textureArray{};
  std::map<std::string, FrameTextures, std::less<>> m_frames;
};
}  // namespace engine
