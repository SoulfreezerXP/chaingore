#pragma once

#include <GLES3/gl3.h>
#include <array>
#include <span>
#include <vector>

#include "engine/Renderer.h"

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
  struct Batch
  {
    GLuint vao{};
    GLuint vertices{};
    GLuint instances{};
    GLsizei vertexCount{};
  };

  static auto initializeBatch( Batch& batch, const std::vector<float>& vertices ) -> void;
  static auto drawBatch( const Batch& batch, const std::vector<Instance>& instances ) -> void;
  GLuint m_program{};
  std::array<GLuint, 2> m_textures{};
  Batch m_box;
  Batch m_sphere;
  Batch m_quad;
  GLuint m_depthProgram{};
  GLuint m_shadowFramebuffer{};
  GLuint m_shadowTexture{};
  GLint m_depthMatrix{};
  GLint m_lightMatrix{};
  GLint m_viewProjection{};
  GLint m_camera{};
  GLint m_normalEnabled{};
  GLint m_lightPositions{};
  GLint m_lightColors{};
};
} // namespace engine
