#pragma once

#include <glm/vec3.hpp>

namespace engine
{
  class Renderer;

  class Entity
  {
  public:
    virtual ~Entity();

    auto attach( Entity& child ) -> void;

    virtual auto update( double deltaTime ) -> void;
    virtual auto draw( Renderer& renderer ) const -> void;

  protected:
    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_rotation{ 0.0F };
    glm::vec3 m_dimensions{ 0.0F };
  };
}  // namespace engine
