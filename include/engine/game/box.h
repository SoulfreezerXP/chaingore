#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmission;

  class Box : public Entity
  {
  public:
    [[nodiscard]] auto color() const -> glm::vec3;
    auto setColor( glm::vec3 color ) -> void;

    [[nodiscard]] auto oldState() const -> const Box* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmission& renderer ) const -> void override;

  private:
    std::unique_ptr< Box > m_oldState;
    glm::vec3 m_color{ 1.0F };
  };
}  // namespace engine::game
