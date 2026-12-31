#include "physics.h"

#include <cmath>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <stdexcept>
#include <utility>

#include "engine/game_ext/entity_state.h"

namespace engine::game_ext
{
  auto applyImpulse( PhysicsState& physics, glm::vec3 impulse ) -> void
  {
    if ( physics.m_mass > 0.F )
      physics.m_velocity += impulse / physics.m_mass;
  }

  auto Physics::integrate( const EntityState& oldState, EntityState& newState,
                           glm::vec3 gravity, float dt ) -> PhysicsStep
  {
    auto& physics = newState.m_physics;
    if ( !std::isfinite( physics.m_mass ) || physics.m_mass < 0.F )
      throw std::invalid_argument( "Mass must be finite and non-negative" );
    PhysicsStep step;
    step.m_linear =
        newState.m_transform.m_position - oldState.m_transform.m_position;
    if ( dt == 0.F )
      return step;

    const auto force = std::exchange( physics.m_force, glm::vec3{ 0.F } );
    if ( force != glm::vec3{} )
      newState.m_dirty = true;
    if ( physics.m_mass == 0.F )
      return step;

    auto acceleration = physics.m_acceleration + force / physics.m_mass;
    if ( physics.m_gravityEnabled )
      acceleration += gravity;

    // Exact displacement for constant acceleration over this tick.
    auto& transform = newState.m_transform;
    const auto travel = physics.m_velocity * dt;
    step.m_linear += travel;
    step.m_deltaVelocity = acceleration * dt;
    step.m_quadratic = .5F * dt * step.m_deltaVelocity;
    transform.m_position += travel + step.m_quadratic;
    physics.m_velocity += step.m_deltaVelocity;

    const float speed = glm::length( physics.m_angularVelocity );
    if ( travel != glm::vec3{} || step.m_deltaVelocity != glm::vec3{} ||
         speed > 0.F )
      newState.m_dirty = true;
    if ( speed > 0.F )
    {
      const auto turn =
          glm::angleAxis( speed * dt, physics.m_angularVelocity / speed );
      transform.m_rotation = glm::normalize( turn * transform.m_rotation );
    }
    return step;
  }
}  // namespace engine::game_ext
