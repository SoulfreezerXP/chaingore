#include "physics.h"

#include <cmath>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <stdexcept>
#include <utility>

#include "engine/game/entity_state.h"

namespace engine::game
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
    const auto scriptedDisplacement =
        newState.m_transform.m_position - oldState.m_transform.m_position;
    if ( dt == 0.F )
      return { .m_linear = scriptedDisplacement };

    const auto force = std::exchange( physics.m_force, glm::vec3{ 0.F } );
    if ( force != glm::vec3{} )
      newState.m_dirty = true;
    if ( physics.m_mass == 0.F )
      return { .m_linear = scriptedDisplacement };

    auto acceleration = physics.m_acceleration + force / physics.m_mass;
    if ( physics.m_gravityEnabled )
      acceleration += gravity;

    auto step = advance( newState.m_transform, physics.m_velocity,
                         physics.m_angularVelocity, acceleration, dt );
    if ( step.m_linear != glm::vec3{} || step.m_deltaVelocity != glm::vec3{} ||
         glm::dot( physics.m_angularVelocity, physics.m_angularVelocity ) >
             0.F )
      newState.m_dirty = true;
    step.m_linear += scriptedDisplacement;
    return step;
  }

  auto Physics::advance( TransformState& transform, glm::vec3& velocity,
                         glm::vec3 angularVelocity, glm::vec3 acceleration,
                         float dt ) -> PhysicsStep
  {
    // Exact displacement for constant acceleration over this tick.
    PhysicsStep step;
    step.m_linear = velocity * dt;
    step.m_deltaVelocity = acceleration * dt;
    step.m_quadratic = .5F * dt * step.m_deltaVelocity;
    transform.m_position += step.m_linear + step.m_quadratic;
    velocity += step.m_deltaVelocity;
    const auto speed = glm::length( angularVelocity );
    if ( speed > 0.F )
    {
      const auto turn = glm::angleAxis( speed * dt, angularVelocity / speed );
      transform.m_rotation = glm::normalize( turn * transform.m_rotation );
    }
    return step;
  }
}  // namespace engine::game
