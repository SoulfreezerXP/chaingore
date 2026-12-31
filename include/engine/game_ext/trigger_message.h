#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>

#include "engine/game_ext/entity_state.h"

namespace engine::game_ext
{
  using EntityId = std::uint64_t;
  // Index in one entity's collision mesh for the reported tick.
  using CollisionShapeId = std::size_t;

  enum class TriggerType : std::uint8_t
  {
    Contact,
    Signal
  };

  // Movement or a shape change initiates a contact test. Two unchanged
  // resting bodies do not repeat it. Each subscribing side receives the
  // first contact of each shape pair per tick.
  // The target is the recipient, even when the contact allows passage.
  struct TriggerMessage
  {
    EntityId m_sourceId;
    EntityId m_targetId;
    TriggerType m_type{ TriggerType::Contact };
    TriggerContextId m_contextId{};
    // Only contacts carry geometry.
    CollisionShapeAttributes m_sourceAttributes{};
    CollisionShapeId m_sourceCollisionShapeId{};
    CollisionShapeId m_targetCollisionShapeId{};
    float m_fraction{};    // 0 = tick start, 1 = tick end.
    glm::vec3 m_point{};   // Approximate world-space contact point.
    glm::vec3 m_normal{};  // From source towards target.
    bool m_blocking{};     // Both shapes are solid.
  };
}  // namespace engine::game_ext
