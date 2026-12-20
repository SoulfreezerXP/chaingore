#pragma once

#include "engine/destructible.h"
#include "engine/model_entity.h"

namespace engine
{
  class ShatterDestructible : public ModelEntity, public Destructible
  {
  public:
    using ModelEntity::ModelEntity;

    [[nodiscard]] auto destructionType() const -> DestructionType final;

    // The caller has already confirmed a hit.
    auto destroy( const CollisionShape& worldArea ) -> bool override;

  private:
    bool m_destroyed{ false };
  };
}  // namespace engine
