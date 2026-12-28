#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "engine/game/trigger.h"

namespace engine::game
{
  class Level;
  class RenderSubmissionInterface;

  using EntityId = std::uint64_t;

  // Controls when update() is called, independently of visibility.
  enum class UpdatePolicy : std::uint8_t
  {
    Always,  // Update regardless of the camera's view.
    Near,    // Update within the relevant area around the view.
    Never    // Do not call update().
  };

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

    // Visual bounds use full local extents in metres, before world rotation.
    // Both boxes stay centred on position(). On each axis, double the distance
    // to the farther side, even when a pose reaches farther in one direction.
    // CollisionShape defines physical contact independently of both boxes.

    // Current simulation pose. Animated models compute this on first use
    // and cache it until the pose changes. For reference placement use
    // Model::naturalDimensions(), measured on the original mesh.
    [[nodiscard]] virtual auto dimensions() const -> glm::vec3;

    // Stable enclosure for registration and culling. May overestimate reach
    // to include all clips, overlays, blends and interpolated render poses.
    // Models share this bound. Animation alone never changes registration.
    [[nodiscard]] virtual auto maxDimensions() const -> glm::vec3;
    // Effective model opacity multiplies the local value by each parent's
    // opacity. Visibility and collision are independent of this multiplier.
    [[nodiscard]] auto opacity() const -> float;
    [[nodiscard]] auto isVisible() const -> bool;

    // Controls update relevance, not rendering visibility.
    [[nodiscard]] auto updatePolicy() const -> UpdatePolicy;
    auto setUpdatePolicy( UpdatePolicy policy ) -> void;

    // Whether the entity may contribute shadows when rendered.
    [[nodiscard]] auto castsShadow() const -> bool;
    auto setCastsShadow( bool enabled ) -> void;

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

    // Blocking collisions constrain movement and velocity for level-owned collidable entities.
    auto setPosition( glm::vec3 position ) -> void;
    auto setRotation( glm::vec3 rotation ) -> void;
    // Set the reference extents for static geometry. Does not scale a mesh.
    auto setDimensions( glm::vec3 dimensions ) -> void;
    // Local alpha multiplier in [0, 1]. Does not modify shared materials.
    auto setOpacity( float opacity ) -> void;
    auto setVisible( bool visible ) -> void;

    // Both entities must belong to the same level. Preserve the world transform.
    // Attached children inherit transforms; detach before moving independently.
    auto attachChild( Entity& child ) -> void;
    auto detachChild( Entity& child ) -> void;
    auto detachFromParent() -> void;

    // Queue a same-level notification; process the batch after all updates.
    auto trigger( Entity& target, TriggerType type ) -> void;
    // React to queued triggers after all entity updates have completed.
    virtual auto onTrigger( const std::vector< Trigger >& triggers ) -> void;

    virtual auto update( double deltaTime ) -> void = 0;
    virtual auto draw( RenderSubmissionInterface& renderer ) const -> void = 0;

  protected:
    // Only valid after insertion. The level repairs this link when moved.
    [[nodiscard]] auto level() const -> const Level&;
    [[nodiscard]] auto sharesLevel( const Entity& other ) const -> bool;

    // Refresh the level registration after changing visual bounds, collision shapes or update policy.
    // Does nothing when the entity does not belong to a level.
    auto updateLevelRegistry() -> void;
    // Notify the level after changing a collider's actual pose or shapes.
    auto updateCollisionState() -> void;

  private:
    // Only the owning level can bind an entity on insertion or level move.
    friend class Level;
    auto bindToLevel( Level& level ) noexcept -> void;

    // Non-owning pointer, assigned and maintained by the owning level.
    Level* m_level{};
    const EntityId m_id;

    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_rotation{ 0.0F };
    glm::vec3 m_dimensions{ 0.0F };
    float m_opacity{ 1.0F };
    bool m_visible{ true };

    // Update relevance and shadow contribution.
    UpdatePolicy m_updatePolicy{ UpdatePolicy::Near };
    bool m_castsShadow{ false };

    glm::vec3 m_velocity{ 0.0F };
    glm::vec3 m_acceleration{ 0.0F };
    glm::vec3 m_angularVelocity{ 0.0F };
    float m_mass{ 0.0F };

    // Non-owning hierarchy links; allocated only for linked entities.
    struct Attachments
    {
      Entity* m_parent{};
      std::vector< Entity* > m_children;
      glm::vec3 m_relativePosition{ 0.0F };
      glm::vec3 m_relativeRotation{ 0.0F };
    };

    std::unique_ptr< Attachments > m_attachments;

    auto updateAttachments() -> void;
  };
}  // namespace engine::game
