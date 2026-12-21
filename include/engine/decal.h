#pragma once

#include <memory>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class Decal : public Entity
  {
  public:
    [[nodiscard]] auto oldState() const -> const Decal* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    std::unique_ptr< Decal > m_oldState;
  };
}  // namespace engine
