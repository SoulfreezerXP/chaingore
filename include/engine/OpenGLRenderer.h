#pragma once

#include <array>
#include <span>
#include <vector>

#include <GLES3/gl3.h>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include "engine/Renderer.h"
#include "engine/RenderQueue.h"
#include "engine/TextureAtlas.h"

namespace engine
{
class OpenGLRenderer final : public Renderer
{
public:
  ~OpenGLRenderer() override;
  auto initialize() -> bool override;
  auto prepareResources( std::span<const FrameID> frameIds ) -> bool override;
  auto render( const RenderQueue& renderQueue ) -> void override;
  auto terminate() -> void override;

private:
  auto drawInstances( GLuint textureId, RenderType type ) -> void;

  TextureAtlas m_textureAtlas;
  GLuint m_program{};
  GLuint m_vertexArray{};
  std::array<GLuint, 3> m_buffers{};
  GLint m_alphaMode{};
  std::vector<glm::vec4> m_rects;
  std::vector<glm::vec2> m_rotationLayers;
  std::vector<glm::vec4> m_regions;
};
}  // namespace engine
