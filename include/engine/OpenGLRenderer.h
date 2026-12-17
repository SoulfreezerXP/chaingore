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
    mutable std::size_t instanceCapacity{};
  };

  struct ModelPart
  {
    Batch batch;
    float material{};
  };
  using ModelParts = std::vector<ModelPart>;
  std::array<ModelParts, static_cast<std::size_t>(Model::Count)> m_models;
  auto initializeModels() -> bool;
  auto drawModels( const OpaqueInstances& instances ) const -> void;

  static auto initializeBatch( Batch& batch, const std::vector<float>& vertices, bool vertexColors = false ) -> void;
  static auto drawBatch( const Batch& batch, const std::vector<Instance>& instances ) -> void;
  GLuint m_program{};
  std::array<GLuint, 2> m_textures{};
  Batch m_box;
  Batch m_sphere;
  Batch m_quad;
  Batch m_particle;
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
  GLint m_lightCount{};
  GLint m_ambient{};
};
} // namespace engine
