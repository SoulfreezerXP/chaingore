#pragma once

#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <string_view>

#include "engine/game/collision_shape.h"

namespace engine::game
{
  class CollidableModelEntity;
  class ModelEntity;
  struct Model;
}  // namespace engine::game

namespace chaingore
{
  // Endpoints in joint space, radius in metres, window in clip fractions.
  struct MeleeAttack
  {
    std::string_view m_clip;
    std::string_view m_joint;
    glm::vec3 m_base;
    glm::vec3 m_tip;
    float m_radius;
    float m_open;
    float m_close;
    int m_damage;
  };

  // Reuse the actor's body boxes as hurtboxes. Trigger volumes do not count.
  [[nodiscard]] auto traceBody( const engine::game::CollidableModelEntity& body,
                                glm::vec3 base, glm::vec3 tip, float radius )
      -> std::optional< float >;

  // One committed attack against one target. Only the animated weapon can
  // deal damage. A contact spends the attack even when the target dodges.
  class MeleeSwing
  {
  public:
    MeleeSwing( const engine::game::Model& model, MeleeAttack attack );
    [[nodiscard]] auto duration() const -> float
    {
      return m_duration;
    }
    [[nodiscard]] auto damage() const -> int
    {
      return m_attack.m_damage;
    }
    [[nodiscard]] auto finished() const -> bool
    {
      return m_elapsed >= m_duration;
    }
    [[nodiscard]] auto stepSize( float dt ) const -> float;
    [[nodiscard]] auto sample(
        const engine::game::ModelEntity& attacker,
        const engine::game::CollidableModelEntity& target,
        const std::optional< engine::game::CollisionShape >& guard, float dt )
        -> std::optional< glm::vec3 >;

  private:
    const engine::game::Model& m_model;
    MeleeAttack m_attack;
    std::size_t m_joint{};
    float m_duration{};
    float m_elapsed{};
    bool m_spent{};
  };
}  // namespace chaingore
