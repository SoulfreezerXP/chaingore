#pragma once

#include "engine/game/asset_id.h"
#include "engine/game/material.h"
#include "engine/game/sound.h"
#include "engine/game/texture.h"

namespace engine::game
{
  struct Model;

  // Read-only, synchronous access to already loaded assets. References are
  // borrowed for the current submission or upload only. Never cache them.
  // Unknown, expired and wrong-type IDs are invalid.
  class AssetReaderInterface
  {
  public:
    [[nodiscard]] virtual auto model( AssetId modelId ) const -> const Model& = 0;
    [[nodiscard]] virtual auto materialData( AssetId materialId ) const
        -> const Material::Data& = 0;
    [[nodiscard]] virtual auto texture( AssetId textureId ) const
        -> const Texture& = 0;
    [[nodiscard]] virtual auto sound( AssetId soundId ) const
        -> const Sound& = 0;

  protected:
    virtual ~AssetReaderInterface() = default;
  };
}  // namespace engine::game
