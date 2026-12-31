#pragma once

#include <cstddef>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game_ext
{
  class SceneRenderer;
  class LevelRegistry;
  struct CollisionBody;

  class Level
  {
  public:
    Level();
    ~Level();
    Level( Level&& ) noexcept;
    auto operator=( Level&& ) noexcept -> Level&;
    Level( const Level& ) = delete;
    auto operator=( const Level& ) -> Level& = delete;

    auto add( std::unique_ptr< Entity > entity ) -> void;

    // World-space acceleration in m/s². Configure between ticks.
    auto setGravity( glm::vec3 gravity ) -> void;
    [[nodiscard]] auto gravity() const noexcept -> glm::vec3
    {
      return m_gravity;
    }

    // Tests the segment between entity centres against other solid shapes
    // in the published snapshot. Both endpoints belong to this level.
    [[nodiscard]] auto hasLineOfSight( EntityId from, EntityId to ) const
        -> bool;

    // During update() only. The current entity is the sender. Signals precede
    // contacts in the recipient's single batch, even for entities without
    // shapes.
    auto sendTriggerMessage( EntityId target, TriggerContextId context ) const
        -> void;

    auto update( double deltaTime,
                 const std::optional< glm::mat4 >& viewProjection = {} )
        -> void;
    auto draw( SceneRenderer& renderer,
               const std::optional< glm::mat4 >& viewProjection = {} ) const
        -> void;

    // The published snapshot stays unchanged through update() and onTrigger().
    [[nodiscard]] auto state( EntityId id ) const -> const EntityState&;
    // Exact local dimensions of the published pose, evaluated on first use.
    [[nodiscard]] auto dimensions( EntityId id ) const -> glm::vec3;
    // Available after publication until the next update reuses the buffer.
    // A failed update leaves only state() available until the next publication.
    [[nodiscard]] auto previousState( EntityId id ) const -> const EntityState&;

  private:
    [[nodiscard]] auto getNewStateIndex() const noexcept -> std::size_t;
    // Only the buffers written last tick can differ.
    auto prepareNewStates() -> void;
    auto trackChanges() -> void;
    [[nodiscard]] auto prepareBody( std::size_t index, bool inRegion )
        -> CollisionBody;
    friend class UpdateState;
    auto clearEntitiesForLevelRegistryUpdate() -> void;
    auto addEntityForLevelRegistryUpdate( std::size_t index ) -> void;
    auto updateRegistry() -> void;
    auto swapStateIndices() noexcept -> void;

    std::vector< std::unique_ptr< Entity > > m_entities;
    std::unique_ptr< LevelRegistry > m_registry;
    std::vector< std::size_t > m_writtenEntities;
    std::set< std::size_t > m_registryUpdates;
    std::unordered_map< EntityId, std::size_t > m_byId;
    mutable std::unordered_map< EntityId, glm::vec3 > m_poseDimensions;
    EntityId m_sender{};
    mutable std::vector< TriggerMessage > m_signals;
    glm::vec3 m_gravity{ 0.F, -9.81F, 0.F };
    bool m_updating{};
    bool m_previousValid{ true };
    std::size_t m_oldStateIndex{ 0 };
  };
}  // namespace engine::game_ext
