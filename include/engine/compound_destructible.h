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

    // Parts are caller-owned, independent entities at prepared world transforms.
    // They must outlive this object and be registered in the level separately.
    auto addPart( ModelEntity& part ) -> void;
    [[nodiscard]] auto parts() const
        -> const std::vector< ModelEntity* >&;

    // The caller has already confirmed a hit. Reveals all prepared parts.
    auto destroy( const CollisionShape& worldArea ) -> bool override;

  private:
    std::vector< ModelEntity* > m_parts;
    bool m_destroyed{ false };
  };
}  // namespace engine
