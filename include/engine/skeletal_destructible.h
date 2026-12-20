#pragma once

#include "engine/destructible.h"
#include "engine/model_entity.h"

namespace engine
{
  class SkeletalDestructible : public ModelEntity, public Destructible
  {
  public:
    using ModelEntity::ModelEntity;

    [[nodiscard]] auto destructionType() const -> DestructionType final;

    // Destruction is not implemented yet.
    auto destroy( const CollisionShape& worldArea ) -> bool override;
  };
}  // namespace engine
