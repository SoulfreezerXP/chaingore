#pragma once

#include <span>
#include <vector>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"
#include "physics.h"

namespace engine::game_ext
{
  // Tick-local references. No copies of either geometry buffer.
  struct CollisionBody
  {
    Entity& m_entity;
    const EntityState& m_start;
    EntityState& m_next;
    PhysicsStep m_step;
    std::vector< TriggerMessage > m_messages{};
  };

  class CollisionHandler
  {
  public:
    static auto resolve( std::span< CollisionBody > bodies ) -> void;
  };
}  // namespace engine::game_ext
