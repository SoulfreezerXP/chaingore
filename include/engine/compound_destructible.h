#pragma once

#include <vector>

#include "engine/destructible.h"
#include "engine/model_entity.h"

namespace engine
{
  class CompoundDestructible : public ModelEntity, public Destructible
  {
  public:
    using ModelEntity::ModelEntity;

    [[nodiscard]] auto destructionType() const -> DestructionType final;

    // Prepared replacement entities may themselves be destructible.
    // The caller owns them and keeps them inactive until needed.
    // Adding a part does not attach or register it in the world.
    auto addPart( ModelEntity& part ) -> void;
    [[nodiscard]] auto parts() const
        -> const std::vector< ModelEntity* >&;

    // destroy() remains abstract until replacement behavior is defined.

  private:
    std::vector< ModelEntity* > m_parts;
  };
}  // namespace engine
