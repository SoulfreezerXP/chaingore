#pragma once

#include <array>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <optional>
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
  class DemoLevel
  {
  public:
    explicit DemoLevel( engine::game::AssetManagerInterface& assets,
                        Remains lost = {} );
    DemoLevel( const DemoLevel& ) = delete;
    auto operator=( const DemoLevel& ) -> DemoLevel& = delete;
    auto update( double dt, const PlayerInput& input,
                 float aspect = 16.F / 9.F ) -> void;
    auto draw( engine::game::DrawInterface& renderer ) const -> void;
    [[nodiscard]] auto player() const -> const PlayerStatus&;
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
    [[nodiscard]] auto viewProjection() const -> glm::mat4;
    auto focus( const PlayerInput& input, float dt ) -> void;
    [[nodiscard]] auto project( glm::vec3 point ) const
        -> std::optional< glm::vec2 >;
    std::array< const PlayerCamera*, 4 > m_views{};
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
    const Boss* m_boss{};
    std::vector< const Enemy* > m_enemies;
    const Enemy* m_target{};
    engine::game::World m_world;
  };
}  // namespace chaingore
