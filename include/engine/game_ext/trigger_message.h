#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>

namespace engine::game_ext
{
  using EntityId = std::uint64_t;
  // Index in one entity's collision mesh for the reported tick.
  using CollisionShapeId = std::size_t;

  // The target is the recipient. Each shape pair reports its first contact
  // once per tick, including contacts that did not stop movement.
  struct TriggerMessage
  {
    EntityId m_sourceId;
    EntityId m_targetId;
    CollisionShapeId m_sourceCollisionShapeId;
    CollisionShapeId m_targetCollisionShapeId;
    float m_fraction;    // 0 = tick start, 1 = tick end.
    glm::vec3 m_point;   // Approximate world-space contact point.
    glm::vec3 m_normal;  // From source towards target.
    bool m_blocking;     // Both shapes are configured to block movement.
  };
}  // namespace engine::game_ext
