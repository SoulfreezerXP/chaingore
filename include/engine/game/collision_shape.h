#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine::game
{
  // Oriented box relative to the owning entity's centre.
  struct CollisionShape
  {
    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_dimensions{ 1.0F };
    glm::vec3 m_rotation{ 0.0F };
  };
}  // namespace engine::game
