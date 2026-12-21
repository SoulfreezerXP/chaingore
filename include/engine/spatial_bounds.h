#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine
{
  struct SpatialBounds
  {
    glm::vec3 m_minimum{};
    glm::vec3 m_maximum{};
  };
}  // namespace engine
