#pragma once

#include <memory>
#include <vector>

#include "engine/game/collidable.h"
#include "engine/game/collision_shape.h"
#include "engine/game/model_entity.h"

namespace engine::game
{
  // Model entity with explicitly configured, independent collision geometry.
  class CollidableModelEntity : public ModelEntity, public Collidable
  {
  public:
    explicit CollidableModelEntity( std::shared_ptr< const Model > model );

    [[nodiscard]] auto collisionShapes() const
        -> const std::vector< CollisionShape >& override;
    // Replace the shapes and refresh the level's candidate index.
    auto setCollisionShapes( std::vector< CollisionShape > shapes ) -> void;

  private:
    std::vector< CollisionShape > m_collisionShapes;
  };
}  // namespace engine::game
