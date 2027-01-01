#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine::game
{
  struct EntityState;
  struct TransformState;

  // Over a fraction t of one tick the displacement is linear*t + quadratic*t².
  // Keeping the coefficients avoids recovering velocity from rounded positions.
  struct PhysicsStep
  {
    glm::vec3 m_linear{};
    glm::vec3 m_quadratic{};
    glm::vec3 m_deltaVelocity{};
  };

  class Physics
  {
  public:
    // Free flight is shared by physical entities and visual particles.
    static auto advance( TransformState& transform, glm::vec3& velocity,
                         glm::vec3 angularVelocity, glm::vec3 acceleration,
                         float dt ) -> PhysicsStep;

    // Include both the scripted displacement and automatic physical motion.
    static auto integrate( const EntityState& oldState, EntityState& newState,
                           glm::vec3 gravity, float dt ) -> PhysicsStep;
  };
}  // namespace engine::game
