#pragma once

#include <GLES3/gl3.h>
#include <emscripten/html5_webgl.h>

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/game/material.h"
#include "engine/renderer/performance_metrics.h"
#include "engine/renderer/renderer_interface.h"

namespace engine::game
{
  class Entity;
  class Texture;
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

  // Direct reference renderer: no interpolation, animation or batching.
  class RendererBasic : public engine::renderer::RendererInterface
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
    auto setPerformanceMetrics( const engine::renderer::PerformanceMetrics& metrics ) -> void override;

    auto pushCamera( const engine::game::Camera* entity ) -> void override;
    auto pushBox( const engine::game::Box* entity ) -> void override;
    auto pushLight( const engine::game::Light* entity ) -> void override;
    auto pushParticles( const engine::game::ParticleBatch* entity ) -> void override;
    auto pushDecal( const engine::game::Decal* entity ) -> void override;
    auto pushModel( const engine::game::ModelEntity* entity ) -> void override;
    auto pushSprite( const engine::game::Sprite* entity ) -> void override;
    auto pushRectangle( const engine::game::Rectangle* entity ) -> void override;
    auto pushText( const engine::game::Text* entity ) -> void override;

  protected:
    // Shared drawing backend. Basic uses current poses, Rich overrides only
    // presentation sampling; neither renderer modifies the simulation.
    static auto transform( glm::vec3 position, glm::vec3 rotation ) -> glm::mat4;
    [[nodiscard]] virtual auto entityTransform( const engine::game::Entity& entity ) const -> glm::mat4;
    [[nodiscard]] virtual auto cameraView( const engine::game::Camera& camera ) const -> glm::mat4;
    [[nodiscard]] virtual auto poseVariesWithinTick( const engine::game::Entity& entity ) const -> bool;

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
    static auto releaseMesh( const MeshBuffers& mesh ) noexcept -> void;
    auto releaseExpiredResources() -> void;
    auto prepareProgram( std::size_t layers, std::size_t lights,
                         std::size_t shadowMaps ) -> void;
    auto prepareShadowMaps( std::size_t count ) -> void;
    [[nodiscard]] auto modelTransform( const engine::game::ModelEntity& entity ) const -> glm::mat4;
    auto drawModels( bool shadowPass ) -> void;
    static auto intersectsClip( const MeshBuffers& buffers,
                                const glm::mat4& mvp ) -> bool;
    auto drawScene( const engine::game::Camera& camera, int width, int height ) -> void;
    static auto compile( GLenum type, const char* source ) -> GLuint;
    static auto bindAttributes() -> void;
    auto meshBuffers( const std::shared_ptr< const engine::game::Mesh >& mesh )
        -> const MeshBuffers&;
    auto bindTexture( const std::shared_ptr< const engine::game::Texture >& texture,
                      GLuint unit, bool repeat ) -> void;
    auto drawMesh( const std::shared_ptr< const engine::game::Mesh >& mesh,
                   const glm::mat4& matrix, const engine::game::Material::Data& material,
                   bool shadowPass = false ) -> void;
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

    std::shared_ptr< const engine::game::Mesh > m_boxMesh;
    glm::mat4 m_viewProjection{ 1.0F };

    std::vector< const engine::game::Camera* > m_cameras;
    std::vector< const engine::game::Box* > m_boxes;
    std::vector< const engine::game::Light* > m_lights;
    std::vector< const engine::game::ParticleBatch* > m_particles;
    std::vector< const engine::game::Decal* > m_decals;
    std::vector< const engine::game::ModelEntity* > m_models;
    std::vector< const engine::game::Sprite* > m_sprites;
    std::vector< const engine::game::Rectangle* > m_rectangles;
    std::vector< const engine::game::Text* > m_texts;
    std::vector< const engine::game::Entity* > m_entities;

    std::unordered_map< std::string, GLint > m_uniforms;
    // Ownership identity survives address reuse without keeping the CPU data alive.
    std::map< std::weak_ptr< const engine::game::Mesh >, MeshBuffers,
              std::owner_less<> > m_meshes;
    std::map< std::weak_ptr< const engine::game::Texture >, GLuint,
              std::owner_less<> > m_textures;

    engine::renderer::PerformanceMetrics m_metrics;
  };
}  // namespace renderer
