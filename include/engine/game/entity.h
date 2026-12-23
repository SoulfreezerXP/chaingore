#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

namespace engine::game
{
  class RenderSubmissionInterface;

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

    // Cartesian, right-handed glTF coordinates: +Y up, XZ ground plane, metres.
    // World position of the centre of the entity's reference bounds.
    [[nodiscard]] auto position() const -> glm::vec3;
    // Orientation about this centre; scaling also uses this centre.
    [[nodiscard]] auto rotation() const -> glm::vec3;
    // Full local bounding-box extent in metres, not a scale factor.
    // Centred at position(); must enclose visible geometry, including animation
    // snapshots and interpolated poses. World-aligned bounds account for rotation.
    [[nodiscard]] auto dimensions() const -> glm::vec3;
    [[nodiscard]] auto isVisible() const -> bool;

    // World-space linear velocity (m/s), acceleration (m/s²),
    // angular velocity (rad/s), and mass (kg).
    // Zero mass excludes the entity from dynamic physics integration.
    [[nodiscard]] auto velocity() const -> glm::vec3;
    [[nodiscard]] auto acceleration() const -> glm::vec3;
    [[nodiscard]] auto angularVelocity() const -> glm::vec3;
    [[nodiscard]] auto mass() const -> float;

    auto setVelocity( glm::vec3 velocity ) -> void;
    auto setAcceleration( glm::vec3 acceleration ) -> void;
    auto setAngularVelocity( glm::vec3 angularVelocity ) -> void;
    auto setMass( float mass ) -> void;

    auto setPosition( glm::vec3 position ) -> void;
    auto setRotation( glm::vec3 rotation ) -> void;
    auto setDimensions( glm::vec3 dimensions ) -> void;
    auto setVisible( bool visible ) -> void;

    auto attachChild( Entity& child ) -> void;
    auto detachChild( Entity& child ) -> void;
    auto detachFromParent() -> void;

    // Snapshot stores rendering properties only, not identity or hierarchy.
    // Returns this entity before its first snapshot.
    [[nodiscard]] virtual auto oldState() const -> const Entity* = 0;
    virtual auto saveOldState() -> void = 0;

    virtual auto update( double deltaTime ) -> void = 0;
    virtual auto draw( RenderSubmissionInterface& renderer ) const -> void = 0;

  protected:
    [[nodiscard]] auto parent() const -> const Entity*;

  private:
    const EntityId m_id;

    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_rotation{ 0.0F };
    glm::vec3 m_dimensions{ 0.0F };
    bool m_visible{ true };

    glm::vec3 m_velocity{ 0.0F };
    glm::vec3 m_acceleration{ 0.0F };
    glm::vec3 m_angularVelocity{ 0.0F };
    float m_mass{ 0.0F };

    Entity* m_parent{};
    std::unique_ptr< std::vector< Entity* > > m_children;
  };
}  // namespace engine::game
