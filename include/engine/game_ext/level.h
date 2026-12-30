#pragma once

#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <unordered_map>
#include <vector>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game_ext
{
  class SceneRenderer;

  class Level
  {
  public:
    auto add( std::unique_ptr< Entity > entity ) -> void;

    // World-space acceleration in m/s². Configure between ticks.
    auto setGravity( glm::vec3 gravity ) -> void;
    [[nodiscard]] auto gravity() const noexcept -> glm::vec3
    {
      return m_gravity;
    }

    auto update( double deltaTime ) -> void;
    auto draw( SceneRenderer& renderer ) const -> void;

    // The published snapshot stays unchanged through update() and onTrigger().
    [[nodiscard]] auto state( EntityId id ) const -> const EntityState&;
    // Available after publication until the next update reuses the buffer.
    // A failed update leaves only state() available until the next publication.
    [[nodiscard]] auto previousState( EntityId id ) const -> const EntityState&;

  private:
    [[nodiscard]] auto newStateIndex() const noexcept -> std::size_t;
    // At tick start, carry forward all fields the update might leave unchanged.
    auto prepareNewStates() -> void;
    auto swapStateIndices() noexcept -> void;

    std::vector< std::unique_ptr< Entity > > m_entities;
    std::unordered_map< EntityId, Entity* > m_byId;
    glm::vec3 m_gravity{ 0.F, -9.81F, 0.F };
    bool m_updating{};
    bool m_previousValid{ true };
    std::size_t m_oldStateIndex{ 0 };
  };
}  // namespace engine::game_ext
