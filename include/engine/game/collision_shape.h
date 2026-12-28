#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine::game
{
  // Oriented box in entity-local space, relative to the entity centre.
  // Position is the box centre, dimensions are full extents in metres, rotation is in radians.
  struct CollisionShape
  {
    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_dimensions{ 1.0F };
    glm::vec3 m_rotation{ 0.0F };
    // If either shape is non-blocking, the pair generates Enter/Exit instead of Contact.
    bool m_blocking{ true };
    // Disable to keep the offset and box orientation fixed in world axes.
    bool m_rotateWithEntity{ true };
    // Opt in only when the box faces represent the visible surface.
    bool m_receivesDecals{};
  };
}  // namespace engine::game
