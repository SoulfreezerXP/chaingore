#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <unordered_set>
#include <vector>

#include "engine/game/entity.h"
#include "engine/game/trigger.h"

namespace engine::game
{
  class Camera;
  class Collidable;
  class CollisionHandler;
  class LevelRegistry;
  class RenderSubmissionInterface;
  class TriggerQueue;

  class Level
  {
  public:
    Level();
    ~Level();
    Level( const Level& ) = delete;
    auto operator=( const Level& ) -> Level& = delete;
    Level( Level&& other ) noexcept;
    auto operator=( Level&& other ) noexcept -> Level&;

    auto add( std::unique_ptr< Entity > entity ) -> void;
    auto saveOldStates() -> void;
    auto update( double deltaTime, const Camera* camera = nullptr,
                 float aspectRatio = 0.0F ) -> void;
    auto draw( RenderSubmissionInterface& renderer, const Camera* camera = nullptr,
               float aspectRatio = 0.0F ) const -> void;

  private:
    friend class Entity;

    // Refresh registration when an owned entity changes its bounds, shapes or policy.
    auto updateLevelRegistry( Entity& entity ) -> void;
    // Refresh spatial membership before notifying the collision handler.
    auto updateCollisionState( Entity& entity ) -> void;

    // Resolve movement for an owned collidable entity before changing its position.
    [[nodiscard]] auto resolveMovement( Entity& entity, const Collidable& collidable,
                                        glm::vec3 targetPosition ) -> glm::vec3;
    // Forward explicit notifications to the level-local queue.
    auto queueTrigger( Entity& source, Entity& target, TriggerType type ) -> void;

    std::vector< std::unique_ptr< Entity > > m_entities;
    std::unique_ptr< LevelRegistry > m_levelRegistry;
    std::unique_ptr< TriggerQueue > m_triggerQueue;
    std::unique_ptr< CollisionHandler > m_collisionHandler;
    // Entities whose old states must be saved at the beginning of the next tick.
    mutable std::unordered_set< Entity* > m_oldStatesToSave;
  };
}  // namespace engine::game
