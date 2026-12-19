#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

namespace engine
{
  class Renderer;

  using EntityId = std::uint64_t;

  class Entity
  {
  public:
    Entity();
    virtual ~Entity();

    Entity( const Entity& ) = delete;
    auto operator=( const Entity& ) -> Entity& = delete;
    Entity( Entity&& ) = delete;
    auto operator=( Entity&& ) -> Entity& = delete;

    [[nodiscard]] auto id() const -> EntityId;
    [[nodiscard]] auto position() const -> glm::vec3;
    [[nodiscard]] auto rotation() const -> glm::vec3;
    [[nodiscard]] auto dimensions() const -> glm::vec3;
    [[nodiscard]] auto isVisible() const -> bool;

    auto setPosition( glm::vec3 position ) -> void;
    auto setRotation( glm::vec3 rotation ) -> void;
    auto setDimensions( glm::vec3 dimensions ) -> void;
    auto setVisible( bool visible ) -> void;

    auto attachChild( Entity& child ) -> void;
    auto detachChild( Entity& child ) -> void;
    auto detachFromParent() -> void;

    virtual auto update( double deltaTime ) -> void = 0;
    virtual auto draw( Renderer& renderer ) const -> void = 0;

  private:
    const EntityId m_id;
    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_rotation{ 0.0F };
    glm::vec3 m_dimensions{ 0.0F };
    bool m_visible{ true };
    Entity* m_parent{};
    std::unique_ptr< std::vector< Entity* > > m_children;
  };
}  // namespace engine
