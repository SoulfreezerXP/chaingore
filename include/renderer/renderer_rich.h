#pragma once

#include <GLES3/gl3.h>
#include <emscripten/html5_webgl.h>

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <cstddef>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/game/asset_id.h"
#include "engine/game/bone.h"
#include "engine/game/entity.h"
#include "engine/game/material.h"
#include "engine/renderer/performance_metrics.h"
#include "engine/renderer/renderer_interface.h"

namespace engine::game
{
  class AssetReaderInterface;
  struct Mesh;
  class Camera;
  class Box;
  class Light;
  class ParticleBatch;
  class Decal;
  class ModelEntity;
  class Sprite;
  class Rectangle;
  class Text;
}

namespace renderer
{

  // WebGL2 renderer with interpolated presentation poses.
  class RendererRich final : public engine::renderer::RendererInterface
  {
  public:
    RendererRich();
    ~RendererRich() override;

    RendererRich( const RendererRich& ) = delete;
    auto operator=( const RendererRich& ) -> RendererRich& = delete;
    RendererRich( RendererRich&& ) = delete;
    auto operator=( RendererRich&& ) -> RendererRich& = delete;

    auto setAssetReader( const engine::game::AssetReaderInterface& assetReader )
        -> void override;
    auto registerResource( engine::game::AssetType type,
                           engine::game::AssetId id ) -> void override;
    auto unregisterResource( engine::game::AssetType type,
                             engine::game::AssetId id ) -> void override;
    auto beginTick() -> void override;
    auto endTick() -> void override;
    auto render( double alpha ) -> void override;
    auto setPerformanceMetrics( const engine::renderer::PerformanceMetrics& metrics ) -> void override;

    auto pushCamera( const engine::game::Camera* entity ) -> void override;
    auto pushBox( const engine::game::Box* entity ) -> void override;
    auto pushDebug( const engine::game::Entity* entity ) -> void override;
    auto pushLight( const engine::game::Light* entity ) -> void override;
    auto pushParticles( const engine::game::ParticleBatch* entity ) -> void override;
    auto pushDecal( const engine::game::Decal* entity ) -> void override;
    auto pushModel( const engine::game::ModelEntity* entity ) -> void override;
    auto pushSprite( const engine::game::Sprite* entity ) -> void override;
    auto pushRectangle( const engine::game::Rectangle* entity ) -> void override;
    auto pushText( const engine::game::Text* entity ) -> void override;

  private:
    // Compact visual state, independent of simulation ownership and update policy.
    struct Pose
    {
      engine::game::EntityId m_id;
      glm::vec3 m_position;
      glm::quat m_orientation;
      std::size_t m_previousIndex;
      float m_opacity{ 1.0F };
      std::size_t m_boneOffset{};
      std::size_t m_boneCount{};
    };

    template< typename T >
    struct Submission
    {
      const T* m_entity;
      std::size_t m_poseIndex;
    };

    static auto transform( glm::vec3 position, glm::vec3 rotation ) -> glm::mat4;
    auto recordPose( const engine::game::Entity& entity ) -> std::size_t;
    auto recordPose( const engine::game::Entity& entity, glm::quat orientation ) -> std::size_t;
    [[nodiscard]] auto previousPose( std::size_t index ) const -> const Pose&;
    [[nodiscard]] auto presentationOpacity( std::size_t index ) const -> float;
    [[nodiscard]] auto presentationPosition( std::size_t index ) const -> glm::vec3;
    [[nodiscard]] auto presentationOrientation( std::size_t index ) const -> glm::quat;
    [[nodiscard]] auto entityTransform( std::size_t index ) const -> glm::mat4;
    [[nodiscard]] auto cameraView( std::size_t index ) const -> glm::mat4;
    [[nodiscard]] auto poseVariesWithinTick( std::size_t index ) const -> bool;

    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    struct TextureSlice
    {
      GLuint m_page{};
      float m_index{};
    };

    struct TextureBinding
    {
      GLuint m_texture{};
      GLuint m_sampler{};
    };

    struct ScreenQuad
    {
      glm::vec4 m_rect;
      glm::vec4 m_color;
      engine::game::AssetId m_texture;
    };

    struct MeshBuffers
    {
      GLuint m_vao{};
      GLuint m_vertices{};
      GLuint m_indices{};
      GLsizei m_count{};
      glm::vec3 m_lower{ 0.0F };
      glm::vec3 m_upper{ 0.0F };
    };

    // Only the immutable values needed before a material is actually bound.
    struct MaterialInfo
    {
      engine::game::AssetId m_id{};
      engine::game::AlphaMode m_alphaMode{};
      std::size_t m_layers{};
    };

    struct ModelSubmission
    {
      engine::game::AssetId m_model;
      MaterialInfo m_materialOverride;
      std::size_t m_poseIndex;
      glm::vec3 m_dimensions;
      bool m_castsShadow;
    };

    struct PartBuffers
    {
      MaterialInfo m_material;
      int m_boneIndex;
      MeshBuffers m_mesh;
    };

    struct ModelBuffers
    {
      glm::vec3 m_center;
      std::vector< PartBuffers > m_parts;
    };

    struct ShadowDraw
    {
      const MeshBuffers* m_mesh;
      engine::game::AssetId m_mask;
      glm::mat4 m_mvp;
    };
    // NOLINTEND(misc-non-private-member-variables-in-classes)

    auto initialize() -> void;
    auto release() noexcept -> void;
    static auto releaseMesh( const MeshBuffers& mesh ) noexcept -> void;
    auto prepareProgram( std::size_t layers, std::size_t lights,
                         std::size_t shadowMaps ) -> void;
    auto prepareShadowMaps( std::size_t count ) -> void;
    [[nodiscard]] auto materialInfo( engine::game::AssetId id ) const
        -> MaterialInfo;
    auto prepareSkinning() -> void;
    // Reuse presentation matrices across camera and shadow passes.
    auto drawModels( const std::vector< glm::mat4 >& matrices, bool shadowPass,
                     const glm::vec3* hazeOrigin = nullptr ) -> void;
    static auto intersectsClip( const MeshBuffers& buffers,
                                const glm::mat4& mvp ) -> bool;
    auto drawScene( const Submission< engine::game::Camera >& submission, int width, int height ) -> void;
    static auto compile( GLenum type, const char* source ) -> GLuint;
    static auto linkProgram( const char* vertex, const char* fragment ) -> GLuint;
    static auto bindAttributes() -> void;
    static auto uploadMesh( const engine::game::Mesh& mesh ) -> MeshBuffers;
    auto prepareTextureArrays( engine::game::AssetId requested ) -> void;
    auto bindTexture( engine::game::AssetId texture, GLuint unit, bool repeat )
        -> float;
    auto bindOpaqueShadow() -> void;
    auto drawShadowBatches( std::vector< ShadowDraw >& shadows ) -> void;
    auto bindMaterial( const engine::game::Material::Data& material, bool shadowPass ) -> void;
    auto drawMesh( const MeshBuffers& buffers, const glm::mat4& matrix,
                   const glm::mat4& mvp ) -> void;
    auto drawBoxes() -> void;
    auto submitQuad( const engine::game::Entity& entity, glm::vec4 color,
                     engine::game::AssetId texture ) -> void;
    auto drawScreenQuads() -> void;
    auto drawMetrics( int width, int height ) -> void;
    auto uniform( const char* name ) -> GLint;

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_context{};
    GLuint m_program{};
    GLuint m_skyProgram{};
    GLint m_skyRays{};
    GLuint m_quadProgram{};
    GLint m_quadRect{};
    GLint m_quadColor{};
    GLint m_quadSlice{};
    GLuint m_whiteTexture{};
    std::vector< TextureBinding > m_bindings{ 1 };
    std::vector< glm::vec4 > m_layerParameters;
    std::vector< GLfloat > m_normalScales;
    GLuint m_repeatSampler{};
    GLuint m_clampSampler{};
    GLuint m_shadowTexture{};
    GLuint m_dummyShadowTexture{};
    std::vector< GLuint > m_shadowFramebuffers;
    std::size_t m_layerSlots{};
    std::size_t m_lightSlots{};
    std::size_t m_shadowSlots{};
    bool m_shadowDirty{ true };
    std::vector< glm::mat4 > m_cachedShadowMatrices;
    GLuint m_screenVao{};
    GLuint m_screenBuffer{};
    GLuint m_boneBuffer{};
    std::size_t m_boneCapacity{};
    std::size_t m_uploadedBoneOffset{};

    MeshBuffers m_boxBuffers;
    glm::mat4 m_viewProjection{ 1.0F };
    float m_alpha{ 1.0F };

    // Only the immediately preceding tick is eligible for interpolation.
    std::vector< Pose > m_previousPoses;
    std::vector< Pose > m_currentPoses;
    std::vector< engine::game::BonePose > m_previousBones;
    std::vector< engine::game::BonePose > m_currentBones;
    std::vector< glm::mat4 > m_skinMatrices;
    std::vector< Submission< engine::game::Camera > > m_cameras;
    std::vector< Submission< engine::game::Box > > m_boxes;
    std::vector< const engine::game::Entity* > m_debugEntities;
    std::vector< Submission< engine::game::Light > > m_lights;
    std::vector< const engine::game::ParticleBatch* > m_particles;
    std::vector< const engine::game::Decal* > m_decals;
    std::vector< ModelSubmission > m_models;
    std::vector< ScreenQuad > m_screenQuads;
    std::vector< const engine::game::Text* > m_texts;

    std::unordered_map< std::string, GLint > m_uniforms;
    const engine::game::AssetReaderInterface* m_assetReader{};
    // Each mesh is keyed by model ID and its immutable part index.
    std::unordered_map< engine::game::AssetId, ModelBuffers > m_modelBuffers;
    std::unordered_map< engine::game::AssetId, TextureSlice > m_textures;
    std::map< GLuint, std::size_t > m_liveLayers;

    engine::renderer::PerformanceMetrics m_metrics;
  };
}  // namespace renderer
