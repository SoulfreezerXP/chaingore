#pragma once

#include <memory>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  // Particle storage and rendering are not implemented yet.
  class ParticleBatch : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const ParticleBatch* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::unique_ptr< ParticleBatch > m_oldState;
  };
}  // namespace engine::game
