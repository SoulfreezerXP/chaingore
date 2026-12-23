#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine::game
{
  // Oriented box in model-local coordinates.
  struct CollisionShape
  {
    glm::vec3 m_offset{ 0.0F };
    glm::vec3 m_halfExtent{ 0.5F };
    glm::vec3 m_rotation{ 0.0F };
  };
}  // namespace engine::game
