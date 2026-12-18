#pragma once

#include <GLES3/gl3.h>

#include <array>
#include <cstddef>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <optional>
#include <span>
#include <vector>

#include "engine/Model3D.h"
#include "engine/RenderQueue.h"
#include "engine/Renderer.h"
#include "engine/TextureStore.h"
#include "engine/opengl/TextureAtlas.h"

namespace engine
{
class OpenGLRenderer final : public Renderer
{
public:
  OpenGLRenderer( const TextureStore& textures,
                  const std::vector<ModelRef>& models,
                  const std::vector<Material>& surfaces )
      : m_textureAtlas( textures ),
        m_resources( models ),
        m_surfaces( surfaces )
  {
  }
  ~OpenGLRenderer() override;
  auto initialize() -> bool override;
  auto render( const RenderQueue& renderQueue ) -> void override;
  auto terminate() -> void override;

private:
  struct Batch
  {
    GLuint vao{};
    GLuint vertices{};
    GLuint indices{};
    GLsizei indexCount{};
    GLuint instances{};
    GLsizei vertexCount{};
    mutable std::size_t instanceCapacity{};
  };

  struct ModelPart
  {
    Batch batch;
    const Material* material{};
  };
  struct Binding
  {
    glm::vec4 layers{}, mapping{}, uv{}, lighting{}, blend{};
    glm::vec4 colorRegion{}, normalRegion{}, baseColor{}, wrap{};
    glm::vec4 secondaryRegion{}, secondaryNormalRegion{}, maskRegion{};
    glm::vec4 maskMapping{}, fade{};
  };
  static_assert( sizeof( Binding ) == 14U * sizeof( glm::vec4 ) );
  struct MaterialBinding
  {
    Binding style;
    std::array<TextureAtlas::Region, 5> textures;
  };
  using ModelParts = std::vector<ModelPart>;
  TextureAtlas m_textureAtlas;
  const std::vector<ModelRef>& m_resources;
  const std::vector<Material>& m_surfaces;
  std::map<ModelID, ModelParts> m_models;
  GLuint m_styles{};
  std::size_t m_meshUploads{};
  auto initializeModel( ModelID id ) -> bool;
  auto drawModels( const OpaqueInstances& instances, bool depth ) -> void;
  [[nodiscard]] auto resolveMaterial( const Material& material )
      -> std::optional<MaterialBinding>;
  auto bindMaterial( const Material& material ) -> bool;
  auto bindSurface( MaterialID id ) -> bool;
  auto drawPrimitiveBatches( const Batch& batch, const PrimitiveBatches& groups,
                             bool depth ) -> void;
  auto drawOrderedPrimitives( const Batch& batch, std::span<const Instance> instances ) -> void;
  auto drawTransparent( const RenderQueue& queue, glm::vec3 direction ) -> void;
  GLint m_maskEnabled{};
  auto prepareTextures( const RenderQueue& queue ) -> void;

  static auto initializeBatch( Batch& batch, const Mesh3D& geometry ) -> void;
  static auto drawBatch( const Batch& batch,
                         std::span<const Instance> instances ) -> void;
  GLuint m_program{};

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
}  // namespace engine
