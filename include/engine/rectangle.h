#pragma once

#include <glm/ext/vector_float4.hpp>
#include <memory>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  // Screen-space position (X/Y, normalized viewport coordinates).
  // Dimensions X/Y are normalized viewport extents. Z is unused.
  class Rectangle : public Entity
  {
  public:
    [[nodiscard]] auto color() const -> glm::vec4;
    auto setColor( glm::vec4 color ) -> void;

    [[nodiscard]] auto oldState() const -> const Rectangle* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    std::unique_ptr< Rectangle > m_oldState;
    glm::vec4 m_color{ 1.0F };
  };
}  // namespace engine
