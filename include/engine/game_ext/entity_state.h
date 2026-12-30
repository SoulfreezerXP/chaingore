#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <vector>

#include "engine/game/bone.h"

namespace engine::game_ext
{
  struct TransformState
  {
    glm::vec3 m_position{ 0.0F };
    glm::quat m_rotation{ 1.0F, 0.0F, 0.0F, 0.0F };
    glm::vec3 m_scale{ 1.0F };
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

  // Entity-local geometry. Procedural shapes have no model template.
  struct CollisionShape
  {
    glm::vec3 m_position{ 0.F };
    glm::vec3 m_dimensions{ 1.F };
    glm::vec3 m_rotation{ 0.F };
    bool m_rotateWithEntity{ true };
    std::optional< std::uint32_t > m_templateIndex{};
    CollisionShapeAttributes m_attributes{ true, true, false, false, false };
  };

  [[nodiscard]] constexpr auto hasCollisionShapeAttribute(
      const CollisionShape& shape, CollisionShapeAttribute attribute ) -> bool
  {
    return shape.m_attributes.at( static_cast< std::size_t >( attribute ) );
  }

  struct GeometryState
  {
    // Both dimensions and collision shapes are local to the entity.
    glm::vec3 m_dimensions{ 0.0F };
    std::vector< CollisionShape > m_collisionMesh;
  };

  struct AppearanceState
  {
    bool m_visible{ true };
    float m_opacity{ 1.0F };
    bool m_castsShadow{};
  };

  // One snapshot at a single point in simulation time.
  struct EntityState
  {
    TransformState m_transform{};
    PhysicsState m_physics{};
    std::optional< AnimationState > m_animation{};
    GeometryState m_geometry{};
    AppearanceState m_appearance{};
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
  };
}  // namespace engine::game_ext
