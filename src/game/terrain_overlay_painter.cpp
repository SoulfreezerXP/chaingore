#include "game/terrain_overlay_painter.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "engine/material.h"
#include "engine/model_entity.h"
#include "engine/texture.h"

namespace game
{
  auto TerrainOverlayPainter::paint(
      std::string id, engine::ModelEntity& tile,
      const engine::Material& material, std::size_t layerIndex,
      std::shared_ptr< const engine::Texture > blendMask )
      -> std::shared_ptr< const engine::Material >
  {
    if ( !blendMask )
      throw std::invalid_argument( "Expected a local blend mask" );

    auto paintedMaterial =
        std::make_shared< engine::Material >( std::move( id ), material );
    auto& layer = paintedMaterial->m_layers.at( layerIndex );
    layer.m_blendMaskTexture = std::move( blendMask );
    layer.m_blendWeight = 1.0F;

    // Shared source materials/textures remain unchanged.
    tile.setMaterialOverride( paintedMaterial );
    return paintedMaterial;
  }
  auto TerrainOverlayPainter::paint(
      std::string id, engine::ModelEntity& tile,
      const engine::Material& material, std::size_t layerIndex,
      const std::vector< std::uint8_t >& maskPixels )
      -> std::shared_ptr< const engine::Material >
  {
    constexpr std::uint32_t resolution{ 512 };
    constexpr std::size_t pixelCount = resolution * resolution;
    if ( maskPixels.size() != pixelCount )
      throw std::invalid_argument( "Expected 512 x 512 mask pixels" );

    std::vector< std::uint8_t > pixels;
    pixels.reserve( pixelCount * 4 );
    for ( const auto value : maskPixels )
      pixels.insert( pixels.end(), { value, value, value, 255 } );

    auto mask = std::make_shared< const engine::Texture >(
        id + "_mask", resolution, resolution, std::move( pixels ) );
    return paint( std::move( id ), tile, material, layerIndex, std::move( mask ) );
  }
}  // namespace game
