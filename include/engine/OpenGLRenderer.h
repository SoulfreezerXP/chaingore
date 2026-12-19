#pragma once

#include <GLES3/gl3.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/mat4x4.hpp>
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
  [[nodiscard]] auto stats() const -> RenderStats override { return m_stats; }

private:
  struct Batch
  {
    GLuint vao{};
    GLuint vertices{};
    GLuint skin{};
    GLuint indices{};
    GLsizei indexCount{};
    GLuint instances{};
    GLsizei vertexCount{};
    mutable std::size_t instanceCapacity{};
  };

  // Backend payload: logical material IDs are resolved to a local style slot.
  struct DrawInstance
  {
    glm::vec3 position;
    glm::vec3 scale;
    glm::vec3 rotation;
    std::uint32_t styleIndex{};
    glm::vec4 color;
    glm::mat4 world;
  };

  struct ModelPart
  {
    Batch batch;
    const Material* material{};
  };
  // GPU payload for the current two-layer backend. The CPU material has
  // an ordered vector of layers; unsupported counts are reported, not truncated.
  struct Binding
  {
    glm::vec4 layer0{}, mapping0{}, transform0{}, lighting{}, layer1{};
    glm::vec4 colorRegion0{}, normalRegion0{}, color{}, wrap0{};
    glm::vec4 colorRegion1{}, normalRegion1{}, maskRegion1{}, maskTransform1{};
    glm::vec4 terrainFade{}, mapping1{}, transform1{}, maskMapping1{};
  };
  static_assert( sizeof( Binding ) == 17U * sizeof( glm::vec4 ) );
  struct MaterialBinding
  {
    Binding style;
    std::array<TextureAtlas::Region, 5> textures;
  };
  // Two rows per material (main face and optional side face).
  static constexpr GLsizei styleFields = 17;
  static constexpr std::size_t stylesPerGroup = 64;
  struct MaterialSlot
  {
    std::size_t group{};
    std::uint32_t styleIndex{};
  };
  struct MaterialGroup
  {
    GLuint table{};
    std::array<GLuint, 10> handles{};
    std::size_t used{};
  };
  using ModelParts = std::vector<ModelPart>;
  TextureAtlas m_textureAtlas;
  const std::vector<ModelRef>& m_resources;
  const std::vector<Material>& m_surfaces;
  std::map<ModelID, ModelParts> m_models;
  std::map<const Material*, MaterialSlot> m_materialSlots;
  std::vector<MaterialGroup> m_materialGroups;
  std::vector<DrawInstance> m_drawInstances;
  std::vector<std::vector<DrawInstance>> m_primitiveRuns;
  GLuint m_defaultMaterialTable{};
  GLuint m_boundMaterialTable{};
  std::size_t m_meshUploads{};
  RenderStats m_stats;
  auto initializeModel( ModelID id ) -> bool;
  auto drawModels( const OpaqueInstances& instances, bool depth,
                   const std::vector<glm::mat4>*& uploadedPose ) -> void;
  [[nodiscard]] auto resolveMaterial( const Material& material )
      -> std::optional<MaterialBinding>;
  [[nodiscard]] auto materialSlot( const Material& material )
      -> std::optional<MaterialSlot>;
  [[nodiscard]] auto surfaceSlot( MaterialID id ) -> std::optional<MaterialSlot>;
  [[nodiscard]] auto createMaterialTable() -> GLuint;
  auto bindMaterialTable( GLuint table ) -> void;
  auto bindGroup( std::size_t group ) -> void;
  static auto appendInstance( std::vector<DrawInstance>& destination,
                              const Instance& instance, std::uint32_t style ) -> void;
  auto drawInstances( const Batch& batch, std::span<const Instance> instances,
                      std::uint32_t style ) -> void;
  auto drawPrimitiveBatches( const Batch& batch, const PrimitiveBatches& groups,
                             bool depth ) -> void;
  auto drawOrderedPrimitives( const Batch& batch, std::span<const Instance> instances ) -> void;
  auto drawTransparent( const RenderQueue& queue, glm::vec3 direction ) -> void;
  GLint m_maskEnabled{};
  GLint m_skinEnabled{};
  GLint m_depthSkinEnabled{};
  GLuint m_jointTexture{};
  auto prepareTextures( const RenderQueue& queue ) -> void;

  static auto initializeBatch( Batch& batch, const Mesh3D& geometry ) -> void;
  auto drawBatch( const Batch& batch,
                         std::span<const DrawInstance> instances ) -> void;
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
  GLint m_cameraTarget{};
  GLint m_normalEnabled{};
  GLint m_lightPositions{};
  GLint m_lightColors{};
  GLint m_lightCount{};
  GLint m_ambient{};
};
}  // namespace engine
