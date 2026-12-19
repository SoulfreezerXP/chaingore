#pragma once

#include <glm/ext/vector_float3.hpp>

#include "engine/entity.h"

namespace engine
{
  class Renderer;

  class Light : public Entity
  {
  public:
    [[nodiscard]] auto color() const -> glm::vec3;
    auto setColor( glm::vec3 color ) -> void;

    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    glm::vec3 m_color{ 1.0F };
  };
}  // namespace engine
