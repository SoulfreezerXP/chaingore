#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <vector>

#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/render_state.h"
#include "engine/game/trigger_message.h"
#include "physics.h"

namespace engine::game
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
    std::optional< std::size_t > m_root{};
    std::vector< CollisionBody* > m_parts{};
    std::span< const TransformStep > m_path{};
    std::vector< TriggerMessage > m_childContacts{};
  };

  class CollisionHandler
  {
  public:
    using BodyLookup = std::function< CollisionBody&( std::size_t ) >;
    static auto resolve( std::set< std::size_t >& movers,
                         const LevelRegistry& registry,
                         const BodyLookup& bodyAt ) -> void;
  };
}  // namespace engine::game
