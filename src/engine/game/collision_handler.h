#pragma once

#include <optional>

#include "engine/game/surface_hit.h"

#include <glm/ext/vector_float3.hpp>
#include <utility>
#include <vector>

namespace engine::game
{
  class Collidable;
  class Entity;
  class LevelRegistry;
  class TriggerQueue;

  // Allowed world position and velocity after sliding along blocking contacts.
  struct MovementResult
  {
    glm::vec3 m_position;
    glm::vec3 m_velocity;
  };

  // Actual volume intersections, grouped by collision partner.
  struct Collision
  {
    Entity* m_entity;
    bool m_blocking;
    bool m_nonBlocking;
  };

  // Continuous translation and intersection tests for oriented collision boxes.
  class CollisionHandler
  {
  public:
    CollisionHandler( const LevelRegistry& levelRegistry, TriggerQueue& triggerQueue );

    // Centred world-axis half extent enclosing all collision shapes.
    [[nodiscard]] static auto collisionExtent( const Entity& entity,
                                                const Collidable& collidable ) -> glm::vec3;

    // Test a pose, not a movement path; no state changes or trigger generation.
    [[nodiscard]] auto checkCollisions( const Entity& entity, const Collidable& source,
                                        glm::vec3 position, glm::vec3 rotation ) const
        -> std::vector< Collision >;

    // After a collider changes, queue Enter/Exit for its actual intersections.
    auto updateCollisions( Entity& entity ) -> void;

    // Resolve translation and sliding, queue reciprocal contacts; do not move entities.
    [[nodiscard]] auto resolveMovement( Entity& entity, const Collidable& source,
                                        glm::vec3 targetPosition ) const -> MovementResult;

    // First blocking entry along a finite segment. Ignores triggers and
    // boxes containing the origin. No movement or contact notifications.
    [[nodiscard]] auto traceSegment( glm::vec3 from, glm::vec3 to ) const
        -> std::optional< SurfaceHit >;

  private:
    const LevelRegistry& m_levelRegistry;
    TriggerQueue& m_triggerQueue;

    // Non-owning entity pairs with an Enter event and a pending Exit event.
    std::vector< std::pair< Entity*, Entity* > > m_enterExitRelations;
  };
}  // namespace engine::game
