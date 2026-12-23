#pragma once

#include <glm/ext/vector_float3.hpp>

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

  // Continuous translation of oriented collision boxes at fixed orientation.
  class CollisionHandler
  {
  public:
    // Centred world-axis half extent enclosing all collision shapes.
    [[nodiscard]] static auto collisionExtent( const Entity& entity,
                                                const Collidable& collidable ) -> glm::vec3;

    // Resolve translation and sliding, queue reciprocal contacts; do not move entities.
    [[nodiscard]] static auto resolveMovement( const LevelRegistry& registry,
                                               TriggerQueue& triggers, Entity& entity,
                                               const Collidable& source,
                                               glm::vec3 targetPosition ) -> MovementResult;
  };
}  // namespace engine::game
