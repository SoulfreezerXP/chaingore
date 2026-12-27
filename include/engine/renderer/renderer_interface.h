#pragma once

#include "engine/game/asset_id.h"
#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  class AssetReaderInterface;
}

namespace engine::renderer
{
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
  class RendererInterface : public game::RenderSubmissionInterface
  {
  public:
    ~RendererInterface() override;

    // The engine supplies the reader before the first registration. An
    // implementation can upload immediately, on demand, or ignore the ID.
    virtual auto setAssetReader( const game::AssetReaderInterface& assetReader )
        -> void = 0;
    virtual auto registerResource( game::AssetType type, game::AssetId id )
        -> void = 0;
    // The CPU asset is already gone. Evict by ID without consulting the reader.
    virtual auto unregisterResource( game::AssetType type, game::AssetId id )
        -> void = 0;

    // Discard previous submissions before each fixed simulation tick.
    // Shutdown submits one final empty set before destroying game objects.
    virtual auto beginTick() -> void = 0;

    // Called after the tick's draw submissions. Finalize them for rendering.
    virtual auto endTick() -> void = 0;

    // Render the last completed submissions at the given interpolation
    // factor (0 = previous tick, 1 = current tick). May be called repeatedly
    // between ticks or before the first tick. Do not advance simulation.
    virtual auto render( double alpha ) -> void = 0;

    // Engine-owned measurements, independent of the renderer implementation.
    virtual auto setPerformanceMetrics( const PerformanceMetrics& metrics ) -> void = 0;

  };
}  // namespace engine::renderer
