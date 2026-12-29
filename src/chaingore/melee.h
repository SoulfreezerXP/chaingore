#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "engine/game/collision_mesh.h"

namespace engine::game
{
  class ModelEntity;
  struct Model;
}  // namespace engine::game

namespace chaingore
{
  // The damage source can be the actor itself or any equipped model.
  struct MeleeAttack
  {
    std::string_view m_clip;
    std::string_view m_collisionShapeName;
    const engine::game::ModelEntity* m_weapon{};
    float m_open;
    float m_close;
    int m_damage;
  };

  // One committed swing, with a single contact even across multiple body zones.
  class MeleeSwing
  {
  public:
    MeleeSwing( const engine::game::Model& model,
                const engine::game::ModelEntity& actor, MeleeAttack attack );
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
    [[nodiscard]] auto sample( const engine::game::ModelEntity& target,
                               const engine::game::ModelEntity* guard,
                               float dt )
        -> std::optional< engine::game::MeshContact >;

  private:
    const engine::game::ModelEntity& m_source;
    MeleeAttack m_attack;
    std::size_t m_collisionShapeIndex;
    float m_duration{};
    float m_elapsed{};
    bool m_spent{};
  };
}  // namespace chaingore
