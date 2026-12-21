#pragma once

#include <memory>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class DecalEmitter : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const DecalEmitter* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    std::unique_ptr< DecalEmitter > m_oldState;
  };
}  // namespace engine
