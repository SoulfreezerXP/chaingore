#pragma once

#include <array>
#include <glm/ext/vector_float4.hpp>
#include <memory>

#include "engine/game/asset_id.h"
#include "engine/game/entity.h"

namespace engine::game
{
  class Texture;

  // Screen coordinates as for Rectangle. Heights are measured from the
  // bottom edge, sampled uniformly from left to right, including both ends.
  // The optional texture and alpha mask stay fixed in the area's local UVs.
  class FilledArea : public Entity
  {
  public:
    using Surface = std::array< float, 32 >;

    auto setFill( float height ) -> void;
    auto setSurface( const Surface& surface ) -> void;
    [[nodiscard]] auto surface() const -> const Surface&;
    auto setColor( glm::vec4 color ) -> void;
    [[nodiscard]] auto color() const -> glm::vec4;
    auto setTexture( std::shared_ptr< const Texture > texture ) -> void;
    [[nodiscard]] auto textureId() const -> AssetId;
    auto setMask( std::shared_ptr< const Texture > mask ) -> void;
    [[nodiscard]] auto maskId() const -> AssetId;

    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    Surface m_surface{};
    glm::vec4 m_color{ 1.F };
    std::shared_ptr< const Texture > m_texture;
    std::shared_ptr< const Texture > m_mask;
  };
}  // namespace engine::game
