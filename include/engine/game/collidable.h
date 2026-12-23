#pragma once

#include <vector>

#include "engine/game/collision_shape.h"

namespace engine::game
{
  // Optional capability of an entity, independent of its visual representation.
  class Collidable
  {
  public:
    virtual ~Collidable() = default;

    // Shapes are relative to the owning entity's centre. An empty list is non-colliding.
    [[nodiscard]] virtual auto collisionShapes() const
        -> const std::vector< CollisionShape >& = 0;
  };
}  // namespace engine::game
