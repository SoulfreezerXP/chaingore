#pragma once

#include <memory>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  class Decal : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const Decal* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::unique_ptr< Decal > m_oldState;
  };
}  // namespace engine::game
