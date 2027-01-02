#pragma once

#include <array>
#include <functional>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "combat.h"
#include "effects.h"
#include "engine/game/trigger_message.h"
#include "engine/game/world.h"
#include "pickup.h"
#include "player_camera.h"
#include "player_controls.h"
#include "scenery.h"
#include "soul_flow.h"
#include "trees.h"
#include "trigger_context.h"

namespace engine::game
{
  class AssetManagerInterface;
  class DrawInterface;
}  // namespace engine::game

namespace chaingore
{
  struct LevelDefinition;
  class Boss;
  struct Remains
  {
    glm::vec3 m_position{};
    unsigned m_gore{};
  };
  class Enemy;
  class Player;
  class WeaponEntity;
  struct PlayerStatus;

  // Game-owned lifetime for a single hunt. Entities borrow input and context
  // storage from here. Read-only actor views are used between published ticks.
  class GameLevel
  {
  public:
    GameLevel( engine::game::AssetManagerInterface& assets,
               const LevelDefinition& definition, Remains lost = {} );
    GameLevel( const GameLevel& ) = delete;
    auto operator=( const GameLevel& ) -> GameLevel& = delete;
    auto update( double dt, const PlayerInput& input,
                 float aspect = 16.F / 9.F ) -> void;
    auto draw( engine::game::DrawInterface& renderer ) const -> void;
    [[nodiscard]] auto player() const -> const PlayerStatus&;
    [[nodiscard]] auto mapCentre() const -> glm::vec2
    {
      return m_mapCentre;
    }
    [[nodiscard]] auto mapWidth() const -> float
    {
      return m_mapWidth;
    }
    // A definition can have many independent placements in the same level.
    [[nodiscard]] auto objectIds( std::string_view name ) const
        -> std::span< const EntityId >;
    [[nodiscard]] auto objectName( EntityId id ) const -> std::string_view;
    [[nodiscard]] auto hasBoss() const -> bool
    {
      return !m_bosses.empty();
    }
    [[nodiscard]] auto position() const -> glm::vec3;
    [[nodiscard]] auto pickupReady() const -> bool;
    [[nodiscard]] auto canRecover() const -> bool;
    [[nodiscard]] auto remains() const -> std::optional< glm::vec3 >;
    [[nodiscard]] auto heading() const -> float;
    [[nodiscard]] auto bossHealth() const -> float;
    [[nodiscard]] auto bossEngaged() const -> bool;
    [[nodiscard]] auto souls() const -> const SoulFlow&
    {
      return m_effects.souls();
    }
    [[nodiscard]] auto feedback() const -> const Feedback&
    {
      return m_feedback;
    }
    [[nodiscard]] auto focusTarget() const -> engine::game::EntityId;
    [[nodiscard]] auto focusPoint() const -> std::optional< glm::vec2 >;
    [[nodiscard]] auto focused() const -> bool
    {
      return m_target != nullptr;
    }
    [[nodiscard]] auto yaw() const -> float
    {
      return m_camera.m_yaw;
    }
    [[nodiscard]] auto world() const -> const engine::game::World&
    {
      return m_world;
    }

  private:
    friend class LevelBuilder;
    std::map< std::string, std::vector< EntityId >, std::less<> > m_objectIds;
    [[nodiscard]] auto viewProjection() const -> glm::mat4;
    auto focus( const PlayerInput& input, float dt ) -> void;
    [[nodiscard]] auto project( glm::vec3 point ) const
        -> std::optional< glm::vec2 >;
    std::array< const PlayerCamera*, 4 > m_views{};
    glm::vec2 m_mapCentre;
    float m_mapWidth;
    float m_aspect{ 16.F / 9.F }, m_occluded{};
    TriggerContexts m_contexts;
    Feedback m_feedback;
    Effects m_effects;
    Trees m_trees;
    std::vector< Fire > m_fires;
    PlayerInput m_input;
    CameraInput m_camera;
    Player* m_player{};
    Interaction m_use;
    WeaponEntity* m_saw{};
    const Pickup* m_remains{};
    std::vector< const Boss* > m_bosses;
    std::vector< const Enemy* > m_enemies;
    const Enemy* m_target{};
    engine::game::World m_world;
  };
}  // namespace chaingore
