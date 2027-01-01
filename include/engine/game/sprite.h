#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "engine/game/asset_id.h"
#include "engine/game/rectangle.h"

namespace engine::game
{
  class DrawInterface;

  class Texture;

  class Sprite : public Rectangle
  {
  public:
    struct WorldAnchor
    {
      glm::vec3 m_previous, m_current;
    };

    [[nodiscard]] auto textureId() const -> AssetId;
    auto setTexture( std::shared_ptr< const Texture > texture ) -> void;

    // Centre the sprite on the interpolated world point. Its size stays
    // in screen coordinates. Clearing the anchor restores the 2D position.
    auto setWorldAnchor( glm::vec3 previous, glm::vec3 current ) -> void
    {
      m_worldAnchor =
          WorldAnchor{ .m_previous = previous, .m_current = current };
    }
    auto clearWorldAnchor() -> void
    {
      m_worldAnchor.reset();
    }
    [[nodiscard]] auto worldAnchor() const
        -> const std::optional< WorldAnchor >&
    {
      return m_worldAnchor;
    }

    auto draw( DrawInterface& renderer ) const -> void override;

  private:
    std::shared_ptr< const Texture > m_texture;
    std::optional< WorldAnchor > m_worldAnchor;
  };
}  // namespace engine::game
