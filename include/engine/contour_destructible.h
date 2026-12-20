#pragma once

#include "engine/destructible.h"
#include "engine/model_entity.h"

namespace engine
{
  class ContourDestructible : public ModelEntity, public Destructible
  {
  public:
    using ModelEntity::ModelEntity;

    [[nodiscard]] auto destructionType() const -> DestructionType final;

    // destroy() remains abstract until contour rendering and collision is defined.
  };
}  // namespace engine
