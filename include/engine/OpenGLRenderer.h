#pragma once

#include <GLES3/gl3.h>
#include <array>
#include <cstddef>
#include <map>
#include <glm/vec4.hpp>
#include <span>
#include <vector>

#include "engine/Renderer.h"
#include "engine/RenderQueue.h"
#include "engine/Model3D.h"
#include "engine/TextureStore.h"

namespace engine
{
class OpenGLRenderer final : public Renderer
{
public:
  OpenGLRenderer( const TextureStore& textures, const std::vector<ModelRef>& models,
                  const std::vector<Material>& surfaces )
      : m_textureStore( textures ), m_resources( models ), m_surfaces( surfaces ) {}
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
    TextureID albedo{};
    TextureID normal{};
  };
  struct GPUTexture
  {
    GLuint handle{};
    GLint layer{};
    glm::vec4 region{};
  };
  struct TexturePage
  {
    GLuint handle{};
    GLsizei width{};
    GLsizei height{};
    GLsizei used{};
    GLsizei capacity{};
  };
  using ModelParts = std::vector<ModelPart>;
  const TextureStore& m_textureStore;
  const std::vector<ModelRef>& m_resources;
  const std::vector<Material>& m_surfaces;
  std::map<ModelID, ModelParts> m_models;
  std::vector<GPUTexture> m_gpuTextures;
  std::vector<TexturePage> m_texturePages;
  std::array<bool, 32> m_uploaded{};
  auto initializeModel( ModelID id ) -> bool;
  auto drawModels( const OpaqueInstances& instances, bool depth ) -> void;
  auto prepareLegacyTextures( const RenderQueue& queue ) -> void;
  auto ensureLegacyTexture( std::size_t layer ) -> bool;
  auto legacyLayer( const Material& material ) const -> int;
  auto gpuTexture( TextureID id ) -> GPUTexture;
  auto bindLegacyTextures() const -> void;
  GLint m_modelColorLayer{};
  GLint m_modelNormalLayer{};
  GLint m_modelColorRegion{};
  GLint m_modelNormalRegion{};
  GLint m_modelHasNormal{};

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
