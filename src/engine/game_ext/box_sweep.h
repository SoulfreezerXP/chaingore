#pragma once

#include <glm/ext/vector_float3.hpp>
#include <optional>

#include "engine/game/collision_mesh.h"
#include "engine/game/collision_shape.h"
#include "engine/game_ext/entity_state.h"

namespace engine::game_ext
{
  struct BoxPath
  {
    const TransformState& m_from;
    const TransformState& m_to;
    const game::CollisionShape& m_start;
    const game::CollisionShape& m_end;
  };

  // Position is supplied separately because a blocking contact can change it.
  [[nodiscard]] auto boxAt( const BoxPath& path, float time,
                            glm::vec3 position ) -> game::CollisionBox;
  [[nodiscard]] auto steps( const BoxPath& path ) -> int;

  struct BoxHit
  {
    float m_fraction;
    glm::vec3 m_point;
    glm::vec3 m_normal;
    bool m_approaching;
  };

  struct BoxOverlap
  {
    glm::vec3 m_normal;  // From B towards A.
    float m_depth;
    glm::vec3 m_point;
  };

  // Minimum separation of the two boxes in their actual end orientations.
  auto overlap( const game::CollisionBox& a, const game::CollisionBox& b )
      -> std::optional< BoxOverlap >;

  // Each centre follows the chord between its endpoints plus
  // quadratic * t * (t - 1). Projected radii vary linearly per pose interval.
  auto sweep( const game::CollisionBox& a, const game::CollisionBox& endA,
              const game::CollisionBox& b, const game::CollisionBox& endB,
              glm::vec3 quadraticA, glm::vec3 quadraticB )
      -> std::optional< BoxHit >;
}  // namespace engine::game_ext
