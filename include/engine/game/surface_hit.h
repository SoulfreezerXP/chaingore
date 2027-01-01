#pragma once

#include <glm/ext/vector_float3.hpp>

#include "engine/game/trigger_message.h"

namespace engine::game
{
  // World-space entry point on a face. Its owner survives replacement of
  // individual shapes, for example when a wall is cut into smaller pieces.
  struct SurfaceHit
  {
    EntityId m_entityId;
    glm::vec3 m_point;
    glm::vec3 m_normal;
    glm::vec3 m_up;
    bool m_rotateWithEntity;
    bool m_receivesDecals;
  };
}  // namespace engine::game
