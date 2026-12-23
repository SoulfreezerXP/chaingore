#pragma once

#include <memory>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmission;

  // Particle storage and rendering are not implemented yet.
  class ParticleBatch : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const ParticleBatch* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmission& renderer ) const -> void override;

  private:
    std::unique_ptr< ParticleBatch > m_oldState;
  };
}  // namespace engine::game
