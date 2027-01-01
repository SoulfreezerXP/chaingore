#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/render_state.h"
#include "engine/game/surface_hit.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  class DrawInterface;
  class LevelRegistry;
  class DecalSystem;
  class ParticleSystem;
  struct CollisionBody;
  struct SurfaceCache;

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

    // Change links between ticks. Both entities already belong to this level.
    // The local transform places the child's pivot at the parent or bone.
    auto addChild( EntityId parent, EntityId child, TransformState local = {} )
        -> void;
    auto addChildToBone( EntityId parent, EntityId child, std::uint32_t bone,
                         TransformState local = {} ) -> void;
    auto detachChild( EntityId child ) -> void;
    [[nodiscard]] auto parentOf( EntityId child ) const -> EntityId;

    // World-space acceleration in m/s². Configure between ticks.
    auto setGravity( glm::vec3 gravity ) -> void;
    [[nodiscard]] auto gravity() const noexcept -> glm::vec3
    {
      return m_gravity;
    }

    // Test against other solid shapes in the published snapshot.
    // The start offset is relative to the observer's centre in world space.
    [[nodiscard]] auto hasLineOfSight( EntityId from, EntityId to,
                                       glm::vec3 startOffset = {} ) const
        -> bool;

    // First surface along a segment. A solid surface can stop a particle
    // even if its owner does not accept a decal.
    [[nodiscard]] auto traceSegment( glm::vec3 from, glm::vec3 to,
                                     EntityId ignore = {} ) const
        -> std::optional< SurfaceHit >;

    // During update() only. The current entity is the sender. Signals precede
    // contacts in the recipient's single batch, even for entities without
    // shapes.
    auto sendTriggerMessage( EntityId target, TriggerContextId context ) const
        -> void;

    auto update( double deltaTime,
                 const std::optional< glm::mat4 >& viewProjection = {} )
        -> void;
    auto draw( DrawInterface& renderer,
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
    friend class ParticleEmitter;
    friend class ParticleSystem;
    [[nodiscard]] auto traceSegment( glm::vec3 from, glm::vec3 to,
                                     EntityId ignore,
                                     SurfaceCache& cache ) const
        -> std::optional< SurfaceHit >;
    friend class DecalEmitter;
    auto clearEntitiesForLevelRegistryUpdate() -> void;
    auto addEntityForLevelRegistryUpdate( std::size_t index ) -> void;
    auto updateRegistry() -> void;
    auto swapStateIndices() noexcept -> void;

    struct Child
    {
      std::size_t m_parent;
      std::size_t m_root;
      std::optional< std::uint32_t > m_bone;
      TransformState m_local, m_previous;
      std::vector< TransformStep > m_path{};
      mutable std::array< AppearanceState, 2 > m_appearance{};
    };
    auto bind( EntityId parent, EntityId child,
               std::optional< std::uint32_t > bone, TransformState local )
        -> void;
    auto refreshLinks( std::size_t changed ) -> void;
    auto preparePath( std::size_t index, bool snap ) -> void;
    auto selectFamilies() -> void;
    auto updateEntities( double deltaTime ) -> void;
    auto drawChild( DrawInterface& renderer, std::size_t index ) const -> void;
    // Same slots as m_entities. Only a child allocates a link.
    std::vector< std::unique_ptr< Child > > m_children;
    std::vector< std::size_t > m_childOrder;
    std::vector< std::unique_ptr< Entity > > m_entities;
    std::unique_ptr< LevelRegistry > m_registry;
    std::unique_ptr< ParticleSystem > m_particleSystem;
    std::unique_ptr< DecalSystem > m_decalSystem;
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
}  // namespace engine::game
