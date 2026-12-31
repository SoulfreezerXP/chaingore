#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <vector>

#include "engine/game/bone.h"

namespace engine::game
{
  struct Model;
  struct Material;
}  // namespace engine::game

namespace engine::game_ext
{
  struct TransformState
  {
    glm::vec3 m_position{ 0.0F };
    glm::quat m_rotation{ 1.0F, 0.0F, 0.0F, 0.0F };
    glm::vec3 m_scale{ 1.0F };

    friend auto operator==( const TransformState&, const TransformState& )
        -> bool = default;
  };

  struct PhysicsState
  {
    // All vectors are in world space. A mass of zero disables automatic
    // motion, but scripted transforms still take part in collision checks.
    glm::vec3 m_velocity{ 0.0F };         // m/s
    glm::vec3 m_acceleration{ 0.0F };     // Persistent extra m/s²
    glm::vec3 m_angularVelocity{ 0.0F };  // rad/s
    glm::vec3 m_force{ 0.0F };            // N for one physics step
    float m_mass{};                       // kg
    bool m_gravityEnabled{ true };

    friend auto operator==( const PhysicsState&, const PhysicsState& )
        -> bool = default;
  };

  // Change velocity immediately by impulse (N·s) divided by mass.
  auto applyImpulse( PhysicsState& physics, glm::vec3 impulse ) -> void;

  struct AnimationState
  {
    std::uint32_t m_clipIndex{};  // Index in the model's animation list.
    float m_timeSeconds{};
    float m_speed{ 1.0F };
    bool m_repeat{ true };
    // Parent-local pose sampled once for geometry and presentation.
    std::vector< game::BonePose > m_pose{};
    // Only held during a clip transition. Both graphics and geometry use
    // m_pose.
    std::vector< game::BonePose > m_blendFrom{};
    float m_blendDuration{};
    float m_blendElapsed{};
    struct Overlay
    {
      std::uint32_t m_clipIndex;
      float m_timeSeconds{};
      float m_fadeSeconds{};

      friend auto operator==( const Overlay&, const Overlay& )
          -> bool = default;
    };
    std::optional< Overlay > m_overlay{};

    friend auto operator==( const AnimationState&, const AnimationState& )
        -> bool = default;
  };

  enum class CollisionShapeAttribute : std::uint8_t
  {
    Solid,            // Only two solid shapes block each other.
    Walkable,         // A side contact can redirect movement up an incline.
    ReceiveContacts,  // Deliver contacts to this shape's own entity.
    Hitbox,
    Hurtbox,
    Count
  };

  using CollisionShapeAttributes =
      std::array< bool, static_cast< std::size_t >(
                            CollisionShapeAttribute::Count ) >;

  // Opaque to the engine. Zero means no context.
  using TriggerContextId = std::uint64_t;

  // Entity-local geometry. Procedural shapes have no model template.
  struct CollisionShape
  {
    glm::vec3 m_position{ 0.F };
    glm::vec3 m_dimensions{ 1.F };
    glm::vec3 m_rotation{ 0.F };
    bool m_rotateWithEntity{ true };
    std::optional< std::uint32_t > m_templateIndex{};
    TriggerContextId m_contextId{};
    CollisionShapeAttributes m_attributes{ true, true, false, false, false };

    friend auto operator==( const CollisionShape&, const CollisionShape& )
        -> bool = default;
  };

  [[nodiscard]] constexpr auto hasCollisionShapeAttribute(
      const CollisionShape& shape, CollisionShapeAttribute attribute ) -> bool
  {
    return shape.m_attributes.at( static_cast< std::size_t >( attribute ) );
  }

  // An attached model is rigidly carried by the owner. Its shapes occupy
  // a range in the owner's mesh, so an attachment cannot hit its own carrier.
  struct AttachmentState
  {
    std::shared_ptr< const game::Model > m_model;
    std::uint32_t m_bone;
    std::size_t m_firstShape;
    TransformState m_local{};
    std::optional< AnimationState > m_animation;

    friend auto operator==( const AttachmentState&, const AttachmentState& )
        -> bool = default;
  };

  struct GeometryState
  {
    // Explicit local size or the model's natural size. For the size of the
    // current animated pose, use Level::dimensions(id).
    glm::vec3 m_dimensions{ 0.0F };
    std::vector< CollisionShape > m_collisionMesh;
    std::vector< AttachmentState > m_attachments;

    friend auto operator==( const GeometryState&, const GeometryState& )
        -> bool = default;
  };

  struct AppearanceState
  {
    bool m_visible{ true };
    float m_opacity{ 1.0F };
    bool m_castsShadow{};
    std::shared_ptr< const game::Material > m_materialOverride{};

    friend auto operator==( const AppearanceState&, const AppearanceState& )
        -> bool = default;
  };

  enum class UpdatePolicy : std::uint8_t
  {
    Near,    // Simulate in the extended camera view.
    Always,  // Simulate independently of the camera.
    Never    // Keep available for rendering and contact queries.
  };

  // One snapshot at a single point in simulation time.
  struct EntityState
  {
    TransformState m_transform{};
    PhysicsState m_physics{};
    std::optional< AnimationState > m_animation{};
    GeometryState m_geometry{};
    AppearanceState m_appearance{};
    UpdatePolicy m_updatePolicy{ UpdatePolicy::Near };
    // Tick-local. Level clears this before swapping the buffers.
    bool m_dirty{};

    friend auto operator==( const EntityState&, const EntityState& )
        -> bool = default;
  };

  class Level;

  // Only this temporary writer knows the level and the entity's slot.
  class UpdateState
  {
    friend class Level;
    friend class Entity;
    friend class ModelEntity;

    EntityState& m_state;
    Level& m_level;
    std::size_t m_index;
    UpdateState( EntityState& state, Level& level, std::size_t index );
    auto registerSpatialChange() -> void;

  public:
    UpdateState( const UpdateState& ) = delete;
    auto operator=( const UpdateState& ) -> UpdateState& = delete;

    [[nodiscard]] auto transform() const -> const TransformState&
    {
      return m_state.m_transform;
    }
    [[nodiscard]] auto geometry() const -> const GeometryState&
    {
      return m_state.m_geometry;
    }
    [[nodiscard]] auto animation() const -> const AnimationState&;
    // A writable reference can outlive the access itself. Reserve a copy
    // even if the caller ends up leaving the value unchanged.
    [[nodiscard]] auto physics() -> PhysicsState&
    {
      m_state.m_dirty = true;
      return m_state.m_physics;
    }
    [[nodiscard]] auto appearance() -> AppearanceState&
    {
      m_state.m_dirty = true;
      return m_state.m_appearance;
    }

    auto setPosition( glm::vec3 position ) -> void;
    auto setRotation( glm::quat rotation ) -> void;
    auto setScale( glm::vec3 scale ) -> void;
    auto setTransform( const TransformState& transform ) -> void;
    auto setDimensions( glm::vec3 dimensions ) -> void;
    auto setGeometry( GeometryState geometry ) -> void;
    auto setCollisionMesh( std::vector< CollisionShape > shapes ) -> void;
    auto setCollisionShape( std::size_t index, CollisionShape shape ) -> void;
    auto setVisible( bool visible ) -> void;
    auto setOpacity( float opacity ) -> void;
    auto setUpdatePolicy( UpdatePolicy policy ) -> void;
    auto setAnimationTime( float seconds ) -> void;
    auto setAnimationRepeat( bool repeat ) -> void;
    auto setAttachmentSpeed( std::size_t index, float speed ) -> void;
    auto clearOverlay() -> void;
    auto clearAnimation() -> void;
  };

  // Borrow the recipient's resolved snapshot for the duration of onTrigger().
  // The collision path is final. A velocity change affects the next movement.
  struct TriggerState
  {
    const TransformState& m_transform;
    PhysicsState& m_physics;
    const std::optional< AnimationState >& m_animation;
    const GeometryState& m_geometry;
    AppearanceState& m_appearance;
    // Takes effect after publication, so a contact can wake a dormant object.
    UpdatePolicy& m_updatePolicy;
  };
}  // namespace engine::game_ext
