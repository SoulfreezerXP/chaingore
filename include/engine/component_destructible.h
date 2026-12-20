#pragma once

#include "engine/destructible.h"
#include "engine/model_entity.h"

namespace engine
{
  class ComponentDestructible : public ModelEntity, public Destructible
  {
  public:
    using ModelEntity::ModelEntity;

    [[nodiscard]] auto destructionType() const -> DestructionType final;

    // Selective component destruction is not implemented yet.
    auto destroy( const CollisionShape& worldArea ) -> bool override;
  };
}  // namespace engine
