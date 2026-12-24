#pragma once


#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  class DecalEmitter : public Entity
  {
  public:
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  };
}  // namespace engine::game
