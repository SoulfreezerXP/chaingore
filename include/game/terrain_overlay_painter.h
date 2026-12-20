#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine
{
  struct Material;
  class ModelEntity;
  class Texture;
}  // namespace engine

namespace game
{
  class TerrainOverlayPainter
  {
  public:
    // Paints one tile with a local blend mask. Use the previously returned
    // material for subsequent layers to preserve existing overlays.
    static auto paint( std::string id, engine::ModelEntity& tile,
                       const engine::Material& material, std::size_t layerIndex,
                       std::shared_ptr< const engine::Texture > blendMask )
        -> std::shared_ptr< const engine::Material >;

    // Creates a local 512 x 512 mask from row-major grayscale pixel values.
    // The caller supplies the complete mask, including previously painted areas.
    static auto paint( std::string id, engine::ModelEntity& tile,
                       const engine::Material& material, std::size_t layerIndex,
                       const std::vector< std::uint8_t >& maskPixels )
        -> std::shared_ptr< const engine::Material >;

    // Future extension: split a terrain-wide overlay bitmap into local
    // masks and paint only the affected tiles.
  };
}  // namespace game
