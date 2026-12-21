#pragma once

#include <vector>

#include "engine/collision_shape.h"

namespace engine
{
  class Collidable
  {
  public:
    virtual ~Collidable() = default;

    // Active collision shapes in entity-local coordinates.
    // An empty collection means that the entity does not block movement.
    [[nodiscard]] virtual auto collisionShapes() const
        -> const std::vector< CollisionShape >& = 0;
  };
}  // namespace engine
