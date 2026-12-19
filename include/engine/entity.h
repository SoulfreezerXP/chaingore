#pragma once

#include <memory>
#include <vector>

#include <glm/ext/vector_float3.hpp>

namespace engine
{
  class Renderer;

  class Entity
  {
  public:
    Entity() = default;
    virtual ~Entity();

    Entity( const Entity& ) = delete;
    auto operator=( const Entity& ) -> Entity& = delete;
    Entity( Entity&& ) = delete;
    auto operator=( Entity&& ) -> Entity& = delete;

    auto attachChild( Entity& child ) -> void;
    auto detachChild( Entity& child ) -> void;
    auto detachFromParent() -> void;

    virtual auto update( double deltaTime ) -> void = 0;
    virtual auto draw( Renderer& renderer ) const -> void = 0;

  private:
    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_rotation{ 0.0F };
    glm::vec3 m_dimensions{ 0.0F };
    Entity* m_parent{};
    std::unique_ptr<std::vector<Entity*>> m_children;
  };
}  // namespace engine
