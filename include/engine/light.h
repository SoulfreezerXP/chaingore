#pragma once

#include <glm/ext/vector_float3.hpp>

#include "engine/entity.h"
#include "engine/spatial_bounds.h"

namespace engine
{
  class Renderer;

  class Light : public Entity
  {
  public:
    [[nodiscard]] auto color() const -> glm::vec3;
    auto setColor( glm::vec3 color ) -> void;
    [[nodiscard]] auto radius() const -> float;
    auto setRadius( float radius ) -> void;
    [[nodiscard]] auto visualBounds() const -> SpatialBounds override;

    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    glm::vec3 m_color{ 1.0F };
    float m_radius{};
  };
}  // namespace engine
