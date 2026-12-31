#pragma once

#include <cstddef>
#include <functional>
#include <set>
#include <vector>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"
#include "physics.h"

namespace engine::game_ext
{
  class LevelRegistry;

  // Tick-local references. No copies of either geometry buffer.
  struct CollisionBody
  {
    Entity& m_entity;
    const EntityState& m_oldState;
    EntityState& m_newState;
    PhysicsStep m_step;
    std::vector< TriggerMessage > m_messages{};
    bool m_simulated{ true };
  };

  class CollisionHandler
  {
  public:
    using BodyLookup = std::function< CollisionBody&( std::size_t ) >;
    static auto resolve( std::set< std::size_t >& movers,
                         const LevelRegistry& registry,
                         const BodyLookup& bodyAt ) -> void;
  };
}  // namespace engine::game_ext
