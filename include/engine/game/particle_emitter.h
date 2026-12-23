#pragma once

#include <memory>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmission;

  class ParticleEmitter : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const ParticleEmitter* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmission& renderer ) const -> void override;

  private:
    std::unique_ptr< ParticleEmitter > m_oldState;
  };
}  // namespace engine::game
