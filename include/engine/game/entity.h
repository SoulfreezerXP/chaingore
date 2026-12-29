#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "engine/game/collision_mesh.h"
#include "engine/game/collision_shape.h"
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
    enum class CollisionMode : std::uint8_t
    {
      QueryOnly,  // Direct queries only. No level traces or automatic contacts.
      Spatial,    // Slide along blocking surfaces in three dimensions.
      Horizontal  // Keep horizontal movement level when sliding.
    };

    Entity();
    virtual ~Entity();

    Entity( const Entity& ) = delete;
    auto operator=( const Entity& ) -> Entity& = delete;
    Entity( Entity&& ) = delete;
    auto operator=( Entity&& ) -> Entity& = delete;

    [[nodiscard]] auto id() const -> EntityId;

    // World position and pivot. For 3D entities, +Y is up and units are metres.
    [[nodiscard]] auto position() const -> glm::vec3;
    // Euler angles in radians. The 3D orientation is Y * X * Z.
    [[nodiscard]] auto rotation() const -> glm::vec3;

    // Full local extents before world rotation. Reference size for placement.
    [[nodiscard]] virtual auto naturalDimensions() const -> glm::vec3;

    // Current visual extents about position().
    [[nodiscard]] virtual auto dimensions() const -> glm::vec3;

    // Stable extents enclosing both visual and collision geometry for registration.
    [[nodiscard]] virtual auto maxDimensions() const -> glm::vec3;

    // Fixed local offset of the maximum box only. Its world centre is
    // position() + rotation applied to this vector. The pivot stays put.
    [[nodiscard]] virtual auto maxDimensionsOffset() const -> glm::vec3
    {
      return glm::vec3{ 0.0F };
    }

    [[nodiscard]] auto collisionMode() const -> CollisionMode
    {
      return m_collisionMode;
    }

    // Local shapes for the current state. Query again after a pose or mesh change.
    [[nodiscard]] virtual auto collisionMesh() const -> const std::vector< CollisionShape >&;
    // An explicit mesh takes precedence, even when empty.
    auto setCollisionMesh( std::vector< CollisionShape > shapes,
                           CollisionMode mode = CollisionMode::Spatial ) -> void;

    // Index in the current mesh. Throws if the name is empty or unknown.
    [[nodiscard]] auto collisionIndex( std::string_view name ) const
        -> std::size_t;
    // Transform one local shape into world space.
    [[nodiscard]] auto collisionBox( std::size_t index ) const -> CollisionBox;
    // First touching pair in the current pose, independent of collision mode.
    [[nodiscard]] auto contactWith( const CollisionBox& source ) const
        -> std::optional< MeshContact >;
    [[nodiscard]] auto contactWith( const Entity& source ) const
        -> std::optional< MeshContact >;

    // Effective opacity multiplies the local value by each parent's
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
    [[nodiscard]] auto velocity() const -> glm::vec3;
    [[nodiscard]] auto acceleration() const -> glm::vec3;
    [[nodiscard]] auto angularVelocity() const -> glm::vec3;
    [[nodiscard]] auto mass() const -> float;

    auto setVelocity( glm::vec3 velocity ) -> void;
    auto setAcceleration( glm::vec3 acceleration ) -> void;
    auto setAngularVelocity( glm::vec3 angularVelocity ) -> void;
    auto setMass( float mass ) -> void;

    // Blocking collisions constrain movement and velocity for entities in a level.
    auto setPosition( glm::vec3 position ) -> void;
    // Rotation updates overlap notifications without constraining the angle.
    auto setRotation( glm::vec3 rotation ) -> void;
    // Positive reference extents supply one box when no other mesh is defined.
    auto setDimensions( glm::vec3 dimensions ) -> void;
    // Local alpha multiplier in [0, 1].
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
    explicit Entity( CollisionMode mode );

    // Per-instance storage for computed shapes. Null for explicitly assigned meshes.
    [[nodiscard]] auto collisionMeshCache() const -> std::vector< CollisionShape >*;

    // Only valid after insertion. The level repairs this link when moved.
    [[nodiscard]] auto level() const -> const Level&;
    [[nodiscard]] auto sharesLevel( const Entity& other ) const -> bool;

    // Refresh spatial and update-policy membership if registered.
    auto updateLevelRegistry() -> void;
    // Refresh overlaps after changing shapes within the registered region.
    auto updateContacts() -> void;

  private:
    auto updateCollisionState() -> void;

    // Only the owning level can bind an entity on insertion or level move.
    friend class Level;
    auto bindToLevel( Level& level ) noexcept -> void;

    // Non-owning pointer, assigned and maintained by the owning level.
    Level* m_level{};
    const EntityId m_id;

    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_rotation{ 0.0F };
    glm::vec3 m_dimensions{ 0.0F };
    mutable std::vector< CollisionShape > m_collisionMesh;
    glm::vec3 m_explicitMeshSize{ 0.0F };
    CollisionMode m_collisionMode{ CollisionMode::QueryOnly };
    bool m_explicitCollisionMesh{};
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
