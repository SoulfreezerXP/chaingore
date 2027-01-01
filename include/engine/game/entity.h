#pragma once

#include <array>
#include <vector>

#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  class Level;
  class DrawInterface;
  struct RenderStates;

  class Entity
  {
  public:
    explicit Entity( EntityState initial = {} );
    virtual ~Entity() = default;

    Entity( const Entity& ) = delete;
    auto operator=( const Entity& ) -> Entity& = delete;
    Entity( Entity&& ) = delete;
    auto operator=( Entity&& ) -> Entity& = delete;

    [[nodiscard]] auto id() const noexcept -> EntityId
    {
      return m_id;
    }

  protected:
    // oldState and level.state(id) refer to the tick start. Only newState is
    // writable.
    virtual auto update( double deltaTime, const Level& level,
                         const EntityState& oldState, UpdateState& newState )
        -> void;
    // One batch per recipient after collision resolution, before publication.
    // Both arguments are valid only during this call.
    virtual auto onTrigger( const std::vector< TriggerMessage >& messages,
                            TriggerState newState ) -> void;

    virtual auto draw( DrawInterface& renderer,
                       const RenderStates& states ) const -> void;

  private:
    friend class Level;

    const EntityId m_id;
    // The level selects the same old and new indices for every entity.
    std::array< EntityState, 2 > m_states{};
  };
}  // namespace engine::game
