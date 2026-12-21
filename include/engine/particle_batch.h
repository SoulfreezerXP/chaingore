#pragma once

#include <memory>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  // Particle storage and rendering are not implemented yet.
  class ParticleBatch : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const ParticleBatch* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    std::unique_ptr< ParticleBatch > m_oldState;
  };
}  // namespace engine
