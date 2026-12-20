#pragma once

#include <glm/ext/vector_float3.hpp>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class Camera : public Entity
  {
  public:
    // Vertical extent of the orthographic view in world metres.
    auto setOrthographicHeight( float height ) -> void;
    [[nodiscard]] auto orthographicHeight() const -> float;

    // Follow the target at a fixed world-space offset, looking toward it.
    // Rotation uses radians, +Z forward, yaw about Y and pitch about X.
    auto track( Entity& target, glm::vec3 offset ) -> void;

    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    float m_orthographicHeight{ 1.0F };
    glm::vec3 m_trackingOffset{ 0.0F };
  };
}  // namespace engine
