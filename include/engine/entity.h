#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine
{
  class Renderer;

  class Entity
  {
  public:
    virtual ~Entity();

    auto attach( Entity& child ) -> void;
    auto detach( Entity& child ) -> void;

    virtual auto update( double deltaTime ) -> void = 0;
    virtual auto draw( Renderer& renderer ) const -> void = 0;

  private:
    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_rotation{ 0.0F };
    glm::vec3 m_dimensions{ 0.0F };
  };
}  // namespace engine
