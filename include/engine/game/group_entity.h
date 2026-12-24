#pragma once

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  // A transform and visibility parent without geometry or collision shapes.
  // Children remain independently owned and registered by the level.
  class GroupEntity : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const GroupEntity* override { return this; }
    auto saveOldState() -> void override {}
    auto update( double ) -> void override {}
    auto draw( RenderSubmissionInterface& ) const -> void override {}
  };
}  // namespace engine::game
