#pragma once

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class DecalEmitter : public Entity
  {
  public:
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;
  };
}  // namespace engine
