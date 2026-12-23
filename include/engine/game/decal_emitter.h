#pragma once

#include <memory>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  class DecalEmitter : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const DecalEmitter* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::unique_ptr< DecalEmitter > m_oldState;
  };
}  // namespace engine::game
