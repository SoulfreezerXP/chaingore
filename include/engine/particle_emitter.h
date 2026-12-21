#pragma once

#include <memory>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class ParticleEmitter : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const ParticleEmitter* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    std::unique_ptr< ParticleEmitter > m_oldState;
  };
}  // namespace engine
