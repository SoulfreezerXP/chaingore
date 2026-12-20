#pragma once

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <string_view>

namespace engine
{
  class Light;
  class ParticleBatch;
  class Decal;
  class Texture;
  struct Material;
  struct Model;

  // TODO: Implement the rendering backend without coupling simulation to GPU state.
  // Keep the following requirements in the renderer design:
  //
  // Frame interpolation: retain previous/current fixed-tick presentation snapshots;
  // interpolate transforms (linear position/scale, shortest-path rotation) using
  // the engine's frame alpha. Never advance simulation during rendering.
  // Use stable instance IDs (EntityId plus sub-instance identity where needed),
  // not object addresses. Define tick boundaries, initialize new instances from
  // their current state, reset history on teleports/world switches, and retire
  // removed instances from history. Culling is not an entity removal.
  //
  // Animation: support skeletal skinning, interpolated poses and smooth clip
  // crossfades. Decide ownership of playback/blending before implementation:
  // gameplay-relevant animation state must not depend on rendering; the renderer
  // handles presentation interpolation and GPU skinning.
  //
  // Shading: vertex colors, material colors, texture layers, normal maps, masks,
  // lighting and alpha modes (opaque, mask, blend); preserve transparent ordering.
  //
  // Texture atlas: pack small images into subregions of 2D array texture layers
  // (sampler2DArray), with region UVs/layer indices, padding and safe mipmaps.
  // Reduce texture bindings by batching compatible formats and sampling states.
  //
  // Instancing and GPU cache: group compatible mesh/material/pass submissions;
  // reuse resident vertex/index buffers, textures and material data. Upload only
  // new/changed resources, release unused GPU resources safely, and measure draw
  // calls, bindings, uploads and memory. Keep CPU asset preloading a separate task.
  class Renderer
  {
  public:
    virtual ~Renderer();

    virtual auto pushBox( glm::vec3 position, glm::vec3 rotation,
                          glm::vec3 dimensions, glm::vec3 color ) -> void = 0;
    virtual auto pushLight( const Light& light ) -> void = 0;
    virtual auto pushParticles( const ParticleBatch& particleBatch ) -> void = 0;
    virtual auto pushDecal( const Decal& decal ) -> void = 0;
    // A non-null override replaces the material of every mesh in this submission.
    virtual auto pushModel( const Model& model, glm::vec3 position,
                            glm::vec3 rotation,
                            glm::vec3 dimensions,
                            const Material* materialOverride = nullptr ) -> void = 0;

    // Screen-space submissions are composited after the 3D scene, in
    // submission order, without camera transforms or depth testing.
    // Position is the top-left corner; position and dimensions use normalized
    // viewport coordinates (0..1 on each axis). Colors are linear RGBA.
    // Textures must remain valid until the submitted frame is consumed.
    virtual auto pushSprite( const Texture& texture, glm::vec2 position,
                             glm::vec2 dimensions, glm::vec4 color ) -> void = 0;
    virtual auto pushRectangle( glm::vec2 position, glm::vec2 dimensions,
                                glm::vec4 color ) -> void = 0;

    // Uses the default font; height is relative to viewport height.
    // The renderer must copy text if it retains the submission.
    virtual auto pushText( std::string_view text, glm::vec2 position,
                           float height, glm::vec4 color ) -> void = 0;
  };
}  // namespace engine
