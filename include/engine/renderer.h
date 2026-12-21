#pragma once

namespace engine
{
  class Camera;
  class Box;
  class Light;
  class ParticleBatch;
  class Decal;
  class ModelEntity;
  class Sprite;
  class Rectangle;
  class Text;
  struct PerformanceMetrics;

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

    // Engine-owned measurements, independent of the renderer implementation.
    virtual auto setPerformanceMetrics( const PerformanceMetrics& metrics ) -> void = 0;

    // Submitted entities are non-null and remain alive until the next beginTick().
    // Rendering reads the current and previous state without changing either.
    virtual auto pushCamera( const Camera* entity ) -> void = 0;
    virtual auto pushBox( const Box* entity ) -> void = 0;
    virtual auto pushLight( const Light* entity ) -> void = 0;
    virtual auto pushParticles( const ParticleBatch* entity ) -> void = 0;
    virtual auto pushDecal( const Decal* entity ) -> void = 0;
    virtual auto pushModel( const ModelEntity* entity ) -> void = 0;
    // Screen-space submissions are composited after the 3D scene, in
    // submission order, without camera transforms or depth testing.
    // Position is the top-left corner in normalized viewport coordinates.
    virtual auto pushSprite( const Sprite* entity ) -> void = 0;
    virtual auto pushRectangle( const Rectangle* entity ) -> void = 0;
    virtual auto pushText( const Text* entity ) -> void = 0;
  };
}  // namespace engine
