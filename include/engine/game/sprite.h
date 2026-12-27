#pragma once

#include <glm/ext/vector_float4.hpp>
#include <memory>

#include "engine/game/asset_id.h"
#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;
  class Texture;

  // Screen-space position (X/Y, normalized viewport coordinates).
  // Dimensions X/Y are normalized viewport extents. Z is unused.
  class Sprite : public Entity
  {
  public:
    [[nodiscard]] auto color() const -> glm::vec4;
    auto setColor( glm::vec4 color ) -> void;

    [[nodiscard]] auto textureId() const -> AssetId;
    auto setTexture( std::shared_ptr< const Texture > texture ) -> void;

    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    glm::vec4 m_color{ 1.0F };
    std::shared_ptr< const Texture > m_texture;
  };
}  // namespace engine::game
