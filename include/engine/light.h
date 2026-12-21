#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/box.h"
#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class Light : public Entity
  {
  public:
    [[nodiscard]] auto color() const -> glm::vec3;
    auto setColor( glm::vec3 color ) -> void;

    [[nodiscard]] auto radius() const -> float;
    auto setRadius( float radius ) -> void;

    [[nodiscard]] auto oldState() const -> const Light* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    auto updateDebugBox() -> void;

    std::unique_ptr< Light > m_oldState;
    Box m_debugBox;
    glm::vec3 m_color{ 1.0F };
    float m_radius{};
  };
}  // namespace engine
