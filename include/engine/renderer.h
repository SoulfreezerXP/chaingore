#pragma once

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <string_view>

namespace engine
{
  class Camera;
  class Light;
  class ParticleBatch;
  class Decal;
  class Texture;
  struct Material;
  struct Model;

  // TODO: Interpolate camera, entity transforms and skeletal poses between
  // fixed ticks; never advance animation or physics here.
  // TODO: Vertex/fragment shading, GPU skinning, layered materials, lighting
  // and correct alpha blending.
  // TODO: Manage 2D texture arrays in multiple size buckets (e.g. 32, 64,
  // 128, 256, 512), balancing GPU memory use and texture bindings.
  // Repeat textures occupy full layers in the best-fitting array; preserve
  // their UV repetition. Pack suitable clamp textures (sprites, UI, glyphs,
  // material textures) into atlas subregions with correct edge filtering.
  // Allocate array capacity on demand within hardware and memory limits.
  // TODO: Instance compatible geometry/material batches to minimize draw calls
  // while respecting transparent order.
  // TODO: Cache GPU resources, avoid redundant uploads and release unused
  // resources safely.
  class Renderer
  {
  public:
    virtual ~Renderer();

    // Called once before each fixed simulation tick. Prepare submissions.
    virtual auto beginTick() -> void = 0;

    // Called after the tick's draw submissions. Finalize them for rendering.
    virtual auto endTick() -> void = 0;

    // Render the last completed submissions at the given interpolation
    // factor (0 = previous tick, 1 = current tick). May be called repeatedly
    // between ticks or before the first tick. Do not advance simulation.
    virtual auto render( double alpha ) -> void = 0;

    virtual auto pushCamera( const Camera& camera ) -> void = 0;
    virtual auto pushBox( glm::vec3 position, glm::vec3 rotation,
                          glm::vec3 dimensions, glm::vec3 color ) -> void = 0;
    virtual auto pushLight( const Light& light ) -> void = 0;
    virtual auto pushParticles( const ParticleBatch& particleBatch )
        -> void = 0;
    virtual auto pushDecal( const Decal& decal ) -> void = 0;

    // A non-null override replaces the material of every mesh in this
    // submission.
    virtual auto pushModel( const Model& model, glm::vec3 position,
                            glm::vec3 rotation, glm::vec3 dimensions,
                            const Material* materialOverride = nullptr )
        -> void = 0;

    // Screen-space submissions are composited after the 3D scene, in
    // submission order, without camera transforms or depth testing.
    // Position is the top-left corner; position and dimensions use normalized
    // viewport coordinates (0..1 on each axis). Colors are linear RGBA.
    // Textures must remain valid until the submitted frame is consumed.
    virtual auto pushSprite( const Texture& texture, glm::vec2 position,
                             glm::vec2 dimensions, glm::vec4 color )
        -> void = 0;
    virtual auto pushRectangle( glm::vec2 position, glm::vec2 dimensions,
                                glm::vec4 color ) -> void = 0;

    // Uses the default font; height is relative to viewport height.
    // The renderer must copy text if it retains the submission.
    virtual auto pushText( std::string_view text, glm::vec2 position,
                           float height, glm::vec4 color ) -> void = 0;
  };
}  // namespace engine
