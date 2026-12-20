#include "game/terrain_overlay_painter.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/material.h"
#include "engine/model_entity.h"

namespace game
{
  auto TerrainOverlayPainter::paint(
      std::string id, engine::ModelEntity& tile,
      const engine::Material& material,
      std::size_t layerIndex,
      std::shared_ptr< const engine::Texture > blendMask )
      -> std::shared_ptr< const engine::Material >
  {
    if ( !blendMask )
    {
      throw std::invalid_argument( "Expected a local blend mask" );
    }

    auto paintedMaterial = std::make_shared< engine::Material >( std::move( id ), material );
    auto& layer = paintedMaterial->m_layers.at( layerIndex );
    layer.m_blendMaskTexture = std::move( blendMask );
    layer.m_blendWeight = 1.0F;

    // TODO: Define mask generation and GPU invalidation for local painting.
    // Shared source materials/textures must remain unchanged.
    tile.setMaterialOverride( paintedMaterial );
    return paintedMaterial;
  }
}  // namespace game
