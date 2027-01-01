#pragma once

#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <span>

#include "engine/game/collision_mesh.h"
#include "engine/game/entity_state.h"
#include "engine/game/render_state.h"

namespace engine::game
{
  struct BoxPath
  {
    const TransformState& m_from;
    const TransformState& m_to;
    const CollisionShape& m_start;
    const CollisionShape& m_end;
    std::span< const TransformStep > m_path{};
  };

  // Position is supplied separately because a blocking contact can change it.
  [[nodiscard]] auto boxAt( const BoxPath& path, float time,
                            glm::vec3 position ) -> OrientedBox;
  [[nodiscard]] auto steps( const BoxPath& path ) -> int;

  struct BoxHit
  {
    float m_fraction;
    glm::vec3 m_point;
    glm::vec3 m_normal;
    bool m_approaching;
    // The same separating axis at the end of this angular interval.
    glm::vec3 m_endNormal{};
    float m_endFraction{ 1.F };
  };

  struct BoxOverlap
  {
    glm::vec3 m_normal;          // From B towards A.
    glm::vec3 m_separationAxis;  // May be constrained to the ground plane.
    float m_depth;
    glm::vec3 m_point;
  };

  // Minimum separation of the two boxes in their actual end orientations.
  auto overlap( const OrientedBox& a, const OrientedBox& b, bool horizontal )
      -> std::optional< BoxOverlap >;

  // Signed gap on the contact normal, pointing from B towards A.
  auto surfaceGap( const OrientedBox& a, const OrientedBox& b,
                   glm::vec3 normal ) -> float;

  // Each centre follows the chord between its endpoints plus
  // quadratic * t * (t - 1). Projected radii vary linearly per pose interval.
  auto sweep( const OrientedBox& a, const OrientedBox& endA,
              const OrientedBox& b, const OrientedBox& endB,
              glm::vec3 quadraticA, glm::vec3 quadraticB )
      -> std::optional< BoxHit >;
}  // namespace engine::game
