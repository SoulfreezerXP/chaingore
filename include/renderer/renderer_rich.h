#pragma once

#include <GLES3/gl3.h>
#include <emscripten/html5_webgl.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/game/asset_id.h"
#include "engine/game/bone.h"
#include "engine/game/camera.h"
#include "engine/game/draw_interface.h"
#include "engine/game/filled_area.h"
#include "engine/game/light.h"
#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/particle_batch.h"
#include "engine/game/render_state.h"
#include "engine/game/sprite.h"
#include "engine/renderer/collision_debug.h"
#include "engine/renderer/performance_metrics.h"
#include "engine/renderer/renderer_interface.h"

namespace engine::game
{
  class AssetReaderInterface;
  struct Mesh;
  class Decal;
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
    auto setCollisionDebug( engine::renderer::CollisionDebug layers ) -> void override
    {
      m_collisionDebug = layers;
    }
    auto setPerformanceMetrics( const engine::renderer::PerformanceMetrics& metrics ) -> void override;

    auto beginOverview( const engine::game::CameraView& camera, glm::vec4 rect )
        -> Overview override;
    auto beginInset( const engine::game::CameraView& camera, glm::vec4 rect )
        -> bool override;
    auto endInset() -> void override;
    auto pushModel( const engine::game::Model& model,
                      const engine::game::RenderStates& states ) -> void override;
    [[nodiscard]] auto modelsOnly() const -> bool override
    {
      return m_submittingInset || m_overviewActive;
    }

    auto pushCamera( const glm::mat4& squareProjection,
                       const engine::game::RenderStates& states ) -> void override;
    auto pushLight( const engine::game::LightSettings& light,
                      const engine::game::RenderStates& states ) -> void override;
    auto pushDebug( const engine::game::RenderState& current,
                      const engine::game::Model* model ) -> void override;

    auto pushBox( glm::vec3 color, const engine::game::RenderStates& states ) -> void override;
    auto setCollisionDebugRange( glm::vec3 center, float radius ) -> void override
    {
      m_collisionDebugCenter = center;
      m_collisionDebugRadius = radius;
    }
    auto pushParticleBatch( const engine::game::ParticleBatch& particleBatch ) -> void override;
    auto pushDecal( const engine::game::Decal& decal ) -> void override;
    auto pushSprite( const engine::game::Sprite& sprite ) -> void override;
    auto pushFilledArea( const engine::game::FilledArea& area )
        -> void override;
    auto pushRectangle( const engine::game::Rectangle& rectangle ) -> void override;
    auto pushText( const engine::game::Text& text ) -> void override;

  private:
    // Compact visual state, independent of simulation ownership and update policy.
    struct Pose
    {
      glm::vec3 m_position;
      glm::quat m_orientation;
      float m_opacity{ 1.0F };
      std::size_t m_boneOffset{};
      std::size_t m_boneCount{};
      glm::vec3 m_scale{ 1.F };
      glm::vec3 m_pivot{};
      std::size_t m_path{};
    };

    struct CameraSubmission
    {
      glm::mat4 m_squareProjection;
      std::size_t m_poseIndex;
    };

    struct LightSubmission
    {
      engine::game::LightSettings m_light;
      std::size_t m_poseIndex;
    };

    struct BoxSubmission
    {
      glm::vec3 m_color, m_dimensions;
      std::size_t m_poseIndex;
    };

    auto recordPair( const engine::game::RenderStates& states ) -> std::size_t;
    [[nodiscard]] auto previousPose( std::size_t index ) const -> const Pose&;
    [[nodiscard]] auto presentationOpacity( std::size_t index ) const -> float;
    [[nodiscard]] auto presentationPosition( std::size_t index ) const -> glm::vec3;
    [[nodiscard]] auto presentationOrientation( std::size_t index ) const -> glm::quat;
    [[nodiscard]] auto entityTransform( std::size_t index ) const -> glm::mat4;
    [[nodiscard]] auto cameraView( std::size_t index ) const -> glm::mat4;
    [[nodiscard]] auto poseVariesWithinTick( std::size_t index ) const -> bool;

    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    // One asset may be colour in a material and a numeric mask elsewhere.
    enum class Texels : std::uint8_t
    {
      Color,
      Raw
    };
    struct TextureSlice
    {
      GLuint m_page{};
      float m_layerIndex{};
    };

    struct TextureBinding
    {
      GLuint m_texture{};
      GLuint m_sampler{};
      std::size_t m_lastUse{};
    };

    struct ScreenQuad
    {
      glm::vec4 m_rect;
      float m_angle;
      glm::vec4 m_color;
      engine::game::AssetId m_textureId;
      std::optional< engine::game::Sprite::WorldAnchor > m_worldAnchor{};
    };

    struct Fill
    {
      std::size_t m_quadIndex;
      engine::game::AssetId m_maskId;
      engine::game::FilledArea::Surface m_surface;
    };

    struct MeshBuffers
    {
      GLuint m_vao{};
      GLuint m_vertexBuffer{};
      GLuint m_indexBuffer{};
      GLsizei m_indexCount{};
      GLenum m_indexType{ GL_UNSIGNED_INT };
      glm::vec3 m_lower{ 0.0F };
      glm::vec3 m_upper{ 0.0F };
    };

    // Only the immutable values needed before a material is actually bound.
    struct MaterialInfo
    {
      engine::game::AssetId m_materialId{};
      engine::game::AlphaMode m_alphaMode{};
      std::size_t m_layerCount{};
    };

    struct ModelSubmission
    {
      engine::game::AssetId m_modelId;
      MaterialInfo m_materialOverride;
      std::size_t m_poseIndex;
      glm::vec3 m_maxDimensions;
      glm::vec3 m_maxDimensionsOffset;
      bool m_castsShadow;
      std::span< const engine::game::BonePose > m_previousBones{};
      std::span< const engine::game::BonePose > m_currentBones{};
    };

    struct PartBuffers
    {
      MaterialInfo m_material;
      int m_boneIndex;
      MeshBuffers m_meshBuffers;
    };

    struct ModelBuffers
    {
      glm::vec3 m_center;
      std::vector< PartBuffers > m_parts;
    };

    // Per-frame state shared by the camera and its shadow passes.
    struct PresentedModel
    {
      glm::mat4 m_matrix;
      glm::vec3 m_maxDimensionsCenter;
      ModelBuffers* m_buffers;
      float m_opacity;
    };

    struct BlendedPart
    {
      const PartBuffers* m_part;
      engine::game::AssetId m_material;
      std::size_t m_poseIndex;
      glm::mat4 m_model;
      float m_depth{};
    };

    struct InstanceDraw
    {
      const MeshBuffers* m_meshBuffers;
      engine::game::AssetId m_materialId;
      const glm::mat4* m_model;
      glm::mat4 m_mvp;
      float m_opacity;
      glm::vec3 m_lower{};
      glm::vec3 m_upper{};
    };
    // NOLINTEND(misc-non-private-member-variables-in-classes)

    auto initialize() -> void;
    auto release() noexcept -> void;
    static auto releaseMesh( const MeshBuffers& buffers ) noexcept -> void;
    auto prepareProgram( std::size_t layers, std::size_t lights,
                         std::size_t shadowMaps ) -> void;
    auto prepareShadowMaps( std::size_t count ) -> void;
    [[nodiscard]] auto materialInfo( engine::game::AssetId materialId ) const
        -> MaterialInfo;
    auto prepareSkinning( std::span< const ModelSubmission > models ) -> void;
    [[nodiscard]] auto collectShadowCasters( std::span< const ModelSubmission > scene,
                                             std::span< const PresentedModel > presented )
        -> bool;
    auto drawShadowMaps( std::span< const ModelSubmission > scene,
                         std::span< const PresentedModel > presented ) -> void;
    enum class ModelPass : std::uint8_t
    {
      Shadow,
      FixedShadow,
      MovingShadow,
      ContactDepth,
      CameraDepth,
      Color
    };

    // Reuse presentation matrices across camera and shadow passes.
    auto drawModels( std::span< const ModelSubmission > models,
                     std::span< const PresentedModel > presented,
                     ModelPass pass, const glm::vec3* hazeOrigin = nullptr,
                     float minCoverage = 0.0F )
        -> void;
    static auto intersectsClip( glm::vec3 lower, glm::vec3 upper,
                                const glm::mat4& mvp ) -> bool;
    auto prepareOverview() -> void;
    auto cacheInset( int x, int y, int width, int height ) -> void;
    auto drawCachedInset() -> void;
    auto drawOverview( int width, int height ) -> void;
    auto drawScene( const CameraSubmission& submission, int width, int height ) -> void;
    static auto compileShader( GLenum type, const char* source ) -> GLuint;
    static auto linkProgram( const char* vertex, const char* fragment ) -> GLuint;
    static auto bindAttributes() -> void;
    static auto uploadMesh( const engine::game::Mesh& mesh ) -> MeshBuffers;
    auto prepareTextureArrays( engine::game::AssetId requestedTextureId,
                               Texels usage ) -> void;
    auto bindTexture( engine::game::AssetId textureId, GLuint unit, bool repeat,
                      Texels usage ) -> float;
    auto resetMaterialUnits() -> void;
    auto bindMaterialTexture( engine::game::AssetId textureId, GLuint slot,
                              bool repeat, Texels usage ) -> float;
    auto bindPlainMaterial() -> void;
    auto bindSkin( const Pose& pose ) -> void;
    auto drawBlendedPart( const BlendedPart& draw ) -> void;
    static auto queueCameraInstance( std::vector< InstanceDraw >& draws,
                                     InstanceDraw draw ) -> void;
    auto drawBatches( std::vector< InstanceDraw >& draws, bool depthPass )
        -> void;
    auto bindMaterial( const engine::game::Material::Data& material, bool shadowPass ) -> void;
    auto drawMesh( const MeshBuffers& buffers, const glm::mat4& matrix,
                   const glm::mat4& mvp ) -> void;
    auto drawBoxes() -> void;
    auto drawCollisionMeshes( int width, int height ) -> void;
    engine::renderer::CollisionDebug m_collisionDebug;
    glm::vec3 m_collisionDebugCenter{};
    float m_collisionDebugRadius{};
    GLuint m_wireProgram{};
    GLint m_wireMatrix{};
    GLint m_wireViewProjection{};
    GLint m_wireRange{};
    GLint m_wireViewport{};
    GLint m_wireColors{};
    GLint m_wireColorCount{};
    struct DebugSubmission
    {
      engine::game::RenderState m_current;
      const engine::game::Model* m_model;
      glm::vec3 m_dimensions;
    };
    std::vector< DebugSubmission > m_debugSubmissions;
    auto submitQuad( const engine::game::Rectangle& rectangle, glm::vec4 color,
                     engine::game::AssetId textureId ) -> void;
    auto drawScreenQuads( int width, int height ) -> void;
    auto prepareMetrics( int width, int height ) -> void;
    auto drawMetrics( int width, int height ) -> void;
    auto uniform( const char* name ) -> GLint;

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_context{};
    struct WorldTarget
    {
      GLuint framebuffer{};
      GLuint depth{};
      GLuint color{};
      GLuint resolve{};
      GLuint texture{};
      int width{};
      int height{};
    };
    WorldTarget m_world;
    GLsizei m_samples{};
    GLenum m_worldFormat{};
    GLuint m_displayProgram{};
    auto resizeWorld( int width, int height ) -> void;
    auto displayWorld() -> void;
    auto releaseWorld() noexcept -> void;
    GLuint m_program{};
    GLuint m_skyProgram{};
    GLint m_skyRays{};
    GLint m_skyAmbient{};
    GLint m_skyDirection{};
    GLint m_skyRadiance{};
    struct QuadProgram
    {
      GLuint m_program{};
      GLint m_rect{};
      GLint m_rotation{};
      GLint m_color{};
      GLint m_slice{};
    };
    QuadProgram m_quad;
    QuadProgram m_fill;
    GLint m_surface{};
    GLint m_maskSlice{};
    GLuint m_whiteTexture{};
    std::vector< TextureBinding > m_textureBindings{ 1 };
    std::vector< GLint > m_materialUnits;
    std::size_t m_materialSerial{};
    std::vector< glm::vec4 > m_materialParameters;
    GLuint m_repeatSampler{};
    GLuint m_clampSampler{};
    GLuint m_shadowTexture{};
    GLuint m_dummyShadowTexture{};
    std::vector< GLuint > m_shadowFramebuffers;
    std::size_t m_layerSlots{};
    struct LightUniforms
    {
      GLint m_type{}, m_position{}, m_direction{}, m_color{};
      GLint m_radius{}, m_cone{}, m_shadow{};
    };
    std::vector< LightUniforms > m_lightUniforms;
    GLint m_materialLocation{};
    std::size_t m_shadowSlots{};
    bool m_shadowDirty{ true };
    std::vector< glm::mat4 > m_cachedShadowMatrices;

    // A depth layer stays valid only for the exact same rigid geometry.
    struct FixedCaster
    {
      engine::game::AssetId m_model;
      engine::game::AssetId m_material;
      glm::mat4 m_matrix;
      friend auto operator==( const FixedCaster&, const FixedCaster& ) -> bool = default;
    };
    std::vector< FixedCaster > m_fixedCasters;
    std::vector< FixedCaster > m_nextCasters;
    std::vector< std::size_t > m_fixedIndices;
    std::vector< std::size_t > m_movingIndices;
    std::array< bool, 4 > m_fixedDepthReady{};
    GLuint m_screenVao{};
    GLuint m_screenBuffer{};
    GLsizei m_metricsVertexCount{};
    int m_metricsWidth{};
    int m_metricsHeight{};
    GLuint m_boneBuffer{};
    std::size_t m_boneCapacity{};
    std::size_t m_uploadedBoneOffset{};

    MeshBuffers m_boxBuffers;
    glm::mat4 m_viewProjection{ 1.0F };
    float m_interpolationAlpha{ 1.0F };

    std::size_t m_skinCount{};
    std::vector< Pose > m_previousPoses;
    std::vector< Pose > m_currentPoses;
    std::vector< std::vector< engine::game::TransformStep > > m_paths;
    std::vector< glm::mat4 > m_skinMatrices;
    std::vector< CameraSubmission > m_cameras;
    std::vector< BoxSubmission > m_boxes;
    std::vector< LightSubmission > m_lights;
    struct ParticlePose
    {
      std::uint64_t m_batch;
      engine::game::ParticleBatch::Instance m_instance;
      std::size_t m_previous;
    };
    struct EffectQuad
    {
      engine::game::AssetId m_texture;
      GLuint m_page;
      float m_depth;
      std::array< glm::vec4, 5 > m_data;
    };
    auto prepareEffects() -> void;
    auto drawEffects( const glm::mat4& view, glm::vec3 eye, bool perspective,
                      bool inset = false ) -> void;
    GLuint m_effectProgram{};
    GLint m_effectProjection{}, m_effectData{};
    std::vector< ParticlePose > m_particles, m_previousParticles;
    std::vector< const engine::game::Decal* > m_decals;
    std::vector< EffectQuad > m_effects;
    // Reuse storage between passes. The submissions still own the frame data.
    std::vector< PresentedModel > m_presented;
    std::vector< InstanceDraw > m_instanceDraws;
    std::vector< const LightSubmission* > m_activeLights;
    std::vector< glm::mat4 > m_lightTransforms;
    std::vector< glm::mat4 > m_shadowMatrices;
    std::vector< GLint > m_shadowIndices;
    std::vector< BlendedPart > m_blended;
    std::vector< ModelSubmission > m_modelSubmissions;
    GLuint m_overviewProgram{};
    GLint m_overviewBounds{};
    GLint m_overviewElevation{};
    GLuint m_overviewFramebuffer{};
    GLuint m_overviewColor{};
    GLuint m_overviewDepth{};
    glm::mat4 m_overviewProjection{};
    glm::vec4 m_overviewRect{};
    double m_overviewExpires{};
    bool m_overviewActive{};
    // Inset poses are fixed within a tick. Capture only after two
    // consecutive ticks with repeated presentations.
    GLuint m_insetTexture{};
    int m_insetWidth{}, m_insetHeight{};
    unsigned m_insetFrames{};
    bool m_repeatedInset{};
    bool m_captureInset{};
    bool m_insetCached{};
    bool m_submittingInset{};
    glm::mat4 m_insetProjection{ 1.F };
    glm::vec4 m_insetRect{};
    std::optional< engine::game::CameraView > m_insetCamera;
    std::size_t m_insetStart{};
    std::size_t m_insetBoneStart{};
    float m_detailThreshold{};
    std::vector< ScreenQuad > m_screenQuads;
    std::vector< Fill > m_fills;
    struct TextLine
    {
      std::size_t m_quadIndex{};
      std::string m_content;
      GLuint m_texture{};
      int m_width{}, m_height{};
    };
    std::vector< TextLine > m_texts;
    std::size_t m_textCount{};
    GLint m_maxTextureSize{};

    std::unordered_map< std::string, GLint > m_uniforms;
    const engine::game::AssetReaderInterface* m_assetReader{};
    // Each mesh is keyed by model ID and its immutable part index.
    std::unordered_map< engine::game::AssetId, ModelBuffers > m_modelBuffers;
    using TextureSlices =
        std::unordered_map< engine::game::AssetId, TextureSlice >;
    TextureSlices m_colorSlices;
    TextureSlices m_rawSlices;
    auto slices( Texels usage ) -> TextureSlices&
    {
      return usage == Texels::Color ? m_colorSlices : m_rawSlices;
    }
    std::map< GLuint, std::size_t > m_liveLayersByPage;

    engine::renderer::PerformanceMetrics m_performanceMetrics;
  };
}  // namespace renderer
