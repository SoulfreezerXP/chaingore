#pragma once

#include <memory>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  class ParticleEmitter : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const ParticleEmitter* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::unique_ptr< ParticleEmitter > m_oldState;
  };
}  // namespace engine::game
