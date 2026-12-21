#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "engine/spatial_bounds.h"
#include "engine/trigger_event.h"

namespace engine
{
  class Renderer;
  class Level;

  enum class UpdateMode : std::uint8_t
  {
    Static,
    Nearby,
    Always
  };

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
    // Right-handed glTF coordinates: +Y up, XZ ground plane; lengths in metres.
    [[nodiscard]] auto position() const -> glm::vec3;
    [[nodiscard]] auto rotation() const -> glm::vec3;
    [[nodiscard]] auto dimensions() const -> glm::vec3;
    [[nodiscard]] auto isVisible() const -> bool;
    [[nodiscard]] auto updateMode() const -> UpdateMode;
    // World-space visual bounds, independent of collision geometry.
    [[nodiscard]] virtual auto visualBounds() const -> SpatialBounds;
    auto setUpdateMode( UpdateMode mode ) -> void;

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

    // TODO: Provide previous/current tick transforms independently of
    // visibility. Prefer compact entity-owned history; storage design remains
    // open. Reset on spawn/teleport.
    virtual auto update( double deltaTime ) -> void = 0;
    virtual auto draw( Renderer& renderer ) const -> void = 0;

    // Queue a signal or contact for another entity in this level.
    auto trigger( Entity& target, TriggerReason reason ) const -> void;
    // Called at most once per tick with all pending events for this entity.
    virtual auto onTrigger( const std::vector< TriggerEvent >& events ) -> void;

  protected:
    [[nodiscard]] auto parent() const -> const Entity*;
    auto notifySpatialChange() -> void;
    [[nodiscard]] auto worldBounds( SpatialBounds local ) const -> SpatialBounds;

  private:
    friend class Level;
    const EntityId m_id;
    Level* m_level{};
    UpdateMode m_updateMode{ UpdateMode::Static };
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
}  // namespace engine
