#pragma once

#include <array>
#include <vector>

#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game_ext
{
  class Level;
  class SceneRenderer;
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

    // The caller supplies the initial state or its own writable tick state.
    static auto setCollisionShapeAttribute( EntityState& state,
                                            CollisionShapeId id,
                                            CollisionShapeAttribute attribute,
                                            bool value ) -> void;
    static auto setCollisionShapeContext( EntityState& state,
                                          CollisionShapeId id,
                                          TriggerContextId context ) -> void;
    static auto setAllCollisionShapesAttribute(
        EntityState& state, CollisionShapeAttribute attribute, bool value )
        -> void;

    static auto setCollisionShapeAttribute( UpdateState& newState,
                                            CollisionShapeId id,
                                            CollisionShapeAttribute attribute,
                                            bool value ) -> void;
    static auto setCollisionShapeContext( UpdateState& newState,
                                          CollisionShapeId id,
                                          TriggerContextId context ) -> void;
    static auto setAllCollisionShapesAttribute(
        UpdateState& newState, CollisionShapeAttribute attribute, bool value )
        -> void;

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

    virtual auto draw( SceneRenderer& renderer,
                       const RenderStates& states ) const -> void;

  private:
    friend class Level;

    const EntityId m_id;
    // The level selects the same old and new indices for every entity.
    std::array< EntityState, 2 > m_states{};
  };
}  // namespace engine::game_ext
