#pragma once

#include <glm/ext/vector_float4.hpp>
#include <memory>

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

    [[nodiscard]] auto texture() const -> const Texture*;
    auto setTexture( std::shared_ptr< const Texture > texture ) -> void;

    [[nodiscard]] auto oldState() const -> const Sprite* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::unique_ptr< Sprite > m_oldState;
    glm::vec4 m_color{ 1.0F };
    std::shared_ptr< const Texture > m_texture;
  };
}  // namespace engine::game
