#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine::game
{
  class Entity;

  // World-space contact on a blocking box. The entity belongs to the level.
  // Never retain an index into its replaceable shape list.
  struct SurfaceHit
  {
    const Entity* m_entity;
    glm::vec3 m_point;
    glm::vec3 m_normal;
    // In-plane axis of the face. Keep the image aligned to the box, even
    // when an individual shape is rotated relative to its owner.
    glm::vec3 m_up;
    bool m_rotateWithEntity;
    bool m_receivesDecals;
  };
}  // namespace engine::game
