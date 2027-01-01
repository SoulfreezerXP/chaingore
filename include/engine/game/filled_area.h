#pragma once

#include <array>
#include <memory>

#include "engine/game/asset_id.h"
#include "engine/game/sprite.h"

namespace engine::game
{
  class DrawInterface;

  class Texture;

  // Screen coordinates as for Rectangle. Heights are measured from the
  // bottom edge, sampled uniformly from left to right, including both ends.
  // The optional texture and alpha mask stay fixed in the area's local UVs.
  class FilledArea : public Sprite
  {
  public:
    using Surface = std::array< float, 32 >;

    auto setFill( float height ) -> void;
    auto setSurface( const Surface& surface ) -> void;
    [[nodiscard]] auto surface() const -> const Surface&;
    auto setMask( std::shared_ptr< const Texture > mask ) -> void;
    [[nodiscard]] auto maskId() const -> AssetId;

    auto draw( DrawInterface& renderer ) const -> void override;

  private:
    Surface m_surface{};
    std::shared_ptr< const Texture > m_mask;
  };
}  // namespace engine::game
