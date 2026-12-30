#pragma once

#include <glm/ext/vector_float3.hpp>
#include <optional>

#include "engine/game/collision_mesh.h"
#include "engine/game_ext/entity_state.h"

namespace engine::game_ext
{
  struct BoxPath
  {
    const TransformState& m_from;
    const TransformState& m_to;
    const CollisionShape& m_start;
    const CollisionShape& m_end;
  };

  // Position is supplied separately because a blocking contact can change it.
  [[nodiscard]] auto boxAt( const BoxPath& path, float time,
                            glm::vec3 position ) -> game::OrientedBox;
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
    glm::vec3 m_separationAxis;  // May be constrained to the ground plane.
    float m_depth;
    glm::vec3 m_point;
  };

  // Minimum separation of the two boxes in their actual end orientations.
  auto overlap( const game::OrientedBox& a, const game::OrientedBox& b,
                bool horizontal ) -> std::optional< BoxOverlap >;

  // Each centre follows the chord between its endpoints plus
  // quadratic * t * (t - 1). Projected radii vary linearly per pose interval.
  auto sweep( const game::OrientedBox& a, const game::OrientedBox& endA,
              const game::OrientedBox& b, const game::OrientedBox& endB,
              glm::vec3 quadraticA, glm::vec3 quadraticB )
      -> std::optional< BoxHit >;
}  // namespace engine::game_ext
