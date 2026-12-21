#pragma once

#include <GLES3/gl3.h>
#include <emscripten/html5_webgl.h>

#include <chrono>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "engine/mesh.h"
#include "engine/renderer.h"

namespace engine
{
  // Direct reference renderer: no interpolation, animation or batching.
  class RendererBasic final : public Renderer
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

    auto pushCamera( const Camera& camera ) -> void override;
    auto pushBox( glm::vec3 position, glm::vec3 rotation,
                  glm::vec3 dimensions, glm::vec3 color ) -> void override;
    auto pushLight( const Light& light ) -> void override;
    auto pushParticles( const ParticleBatch& particleBatch ) -> void override;
    auto pushDecal( const Decal& decal ) -> void override;
    auto pushModel( const Model& model, glm::vec3 position,
                    glm::vec3 rotation, glm::vec3 dimensions,
                    const Material* materialOverride ) -> void override;
    auto pushSprite( const Texture& texture, glm::vec2 position,
                     glm::vec2 dimensions, glm::vec4 color ) -> void override;
    auto pushRectangle( glm::vec2 position, glm::vec2 dimensions,
                        glm::vec4 color ) -> void override;
    auto pushText( std::string_view text, glm::vec2 position,
                   float height, glm::vec4 color ) -> void override;

  private:
    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    struct ModelSubmission
    {
      const Model* m_model;
      glm::vec3 m_position;
      glm::vec3 m_rotation;
      const Material* m_material;
    };

    struct BoxSubmission
    {
      glm::vec3 m_position;
      glm::vec3 m_rotation;
      glm::vec3 m_dimensions;
      glm::vec3 m_color;
    };

    struct LightSubmission
    {
      glm::vec3 m_position{ 0.0F };
      glm::vec3 m_color{ 0.0F };
      float m_radius{};
    };

    struct MeshBuffers
    {
      GLuint m_vao{};
      GLuint m_vertices{};
      GLuint m_indices{};
      GLsizei m_count{};
    };
    // NOLINTEND(misc-non-private-member-variables-in-classes)

    auto initialize() -> void;
    auto release() noexcept -> void;
    static auto compile( GLenum type, const char* source ) -> GLuint;
    static auto transform( glm::vec3 position, glm::vec3 rotation ) -> glm::mat4;
    static auto bindAttributes() -> void;
    auto meshBuffers( const Mesh& mesh ) -> const MeshBuffers&;
    auto bindTexture( const Texture* texture, GLuint unit, bool repeat ) -> void;
    auto drawMesh( const Mesh& mesh, const glm::mat4& matrix,
                   const Material& material ) -> void;
    auto drawBoxes() -> void;
    auto drawMetrics( int width, int height ) -> void;
    auto uniform( const char* name ) const -> GLint;

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_context{};
    GLuint m_program{};
    GLuint m_whiteTexture{};
    GLuint m_screenVao{};
    GLuint m_screenBuffer{};

    Mesh m_boxMesh;
    const Camera* m_camera{};
    LightSubmission m_light;
    glm::mat4 m_viewProjection{ 1.0F };

    std::vector< ModelSubmission > m_models;
    std::vector< BoxSubmission > m_boxes;

    std::unordered_map< const Mesh*, MeshBuffers > m_meshes;
    std::unordered_map< const Texture*, GLuint > m_textures;

    std::chrono::steady_clock::time_point m_sampleStart{
        std::chrono::steady_clock::now() };
    unsigned int m_frames{};
    unsigned int m_ticks{};
    unsigned int m_fps{};
    unsigned int m_tps{};
  };
}  // namespace engine
