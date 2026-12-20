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

    // destroy() remains abstract until skeletal destruction is defined.
  };
}  // namespace engine
