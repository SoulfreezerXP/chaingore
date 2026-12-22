#pragma once

#include <GLES3/gl3.h>
#include <emscripten/html5_webgl.h>

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "engine/mesh.h"
#include "engine/performance_metrics.h"
#include "engine/renderer.h"

namespace engine
{
  class Entity;
  class Texture;
  struct Material;

  // Direct reference renderer: no interpolation, animation or batching.
  class RendererBasic : public Renderer
  {
  public:
    RendererBasic();
    ~RendererBasic() override;

    RendererBasic( const RendererBasic& ) = delete;
    auto operator=( const RendererBasic& ) -> RendererBasic& = delete;
    RendererBasic( RendererBasic&& ) = delete;
    auto operator=( RendererBasic&& ) -> RendererBasic& = delete;

    auto beginTick() -> void override;
    auto endTick() -> void override;
    auto render( double alpha ) -> void override;
    auto setPerformanceMetrics( const PerformanceMetrics& metrics ) -> void override;

    auto pushCamera( const Camera* entity ) -> void override;
    auto pushBox( const Box* entity ) -> void override;
    auto pushLight( const Light* entity ) -> void override;
    auto pushParticles( const ParticleBatch* entity ) -> void override;
    auto pushDecal( const Decal* entity ) -> void override;
    auto pushModel( const ModelEntity* entity ) -> void override;
    auto pushSprite( const Sprite* entity ) -> void override;
    auto pushRectangle( const Rectangle* entity ) -> void override;
    auto pushText( const Text* entity ) -> void override;

  protected:
    // Shared drawing backend. Basic uses current poses, Rich overrides only
    // presentation sampling; neither renderer modifies the simulation.
    static auto transform( glm::vec3 position, glm::vec3 rotation ) -> glm::mat4;
    [[nodiscard]] virtual auto entityTransform( const Entity& entity ) const -> glm::mat4;
    [[nodiscard]] virtual auto cameraView( const Camera& camera ) const -> glm::mat4;
    [[nodiscard]] virtual auto poseVariesWithinTick( const Entity& entity ) const -> bool;

  private:
    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    struct MeshBuffers
    {
      GLuint m_vao{};
      GLuint m_vertices{};
      GLuint m_indices{};
      GLsizei m_count{};
      glm::vec3 m_lower{ 0.0F };
      glm::vec3 m_upper{ 0.0F };
    };
    // NOLINTEND(misc-non-private-member-variables-in-classes)

    auto initialize() -> void;
    auto release() noexcept -> void;
    auto prepareProgram( std::size_t layers, std::size_t lights,
                         std::size_t shadowMaps ) -> void;
    auto prepareShadowMaps( std::size_t count ) -> void;
    [[nodiscard]] auto modelTransform( const ModelEntity& entity ) const -> glm::mat4;
    auto drawModels( bool shadowPass ) -> void;
    static auto intersectsClip( const MeshBuffers& buffers,
                                const glm::mat4& mvp ) -> bool;
    auto drawScene( const Camera& camera, int width, int height ) -> void;
    static auto compile( GLenum type, const char* source ) -> GLuint;
    static auto bindAttributes() -> void;
    auto meshBuffers( const Mesh& mesh ) -> const MeshBuffers&;
    auto bindTexture( const Texture* texture, GLuint unit, bool repeat ) -> void;
    auto drawMesh( const Mesh& mesh, const glm::mat4& matrix,
                   const Material& material, bool shadowPass = false ) -> void;
    auto drawBoxes() -> void;
    auto drawMetrics( int width, int height ) -> void;
    auto uniform( const char* name ) -> GLint;

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_context{};
    GLuint m_program{};
    GLuint m_whiteTexture{};
    GLuint m_repeatSampler{};
    GLuint m_clampSampler{};
    GLuint m_shadowTexture{};
    GLuint m_dummyShadowTexture{};
    GLuint m_shadowFramebuffer{};
    std::size_t m_layerSlots{};
    std::size_t m_lightSlots{};
    std::size_t m_shadowSlots{};
    std::size_t m_allocatedShadowMaps{};
    bool m_shadowDirty{ true };
    GLuint m_screenVao{};
    GLuint m_screenBuffer{};

    Mesh m_boxMesh;
    glm::mat4 m_viewProjection{ 1.0F };

    std::vector< const Camera* > m_cameras;
    std::vector< const Box* > m_boxes;
    std::vector< const Light* > m_lights;
    std::vector< const ParticleBatch* > m_particles;
    std::vector< const Decal* > m_decals;
    std::vector< const ModelEntity* > m_models;
    std::vector< const Sprite* > m_sprites;
    std::vector< const Rectangle* > m_rectangles;
    std::vector< const Text* > m_texts;
    std::vector< const Entity* > m_entities;

    std::unordered_map< std::string, GLint > m_uniforms;
    std::unordered_map< const Mesh*, MeshBuffers > m_meshes;
    std::unordered_map< const Texture*, GLuint > m_textures;

    PerformanceMetrics m_metrics;
  };
}  // namespace engine
