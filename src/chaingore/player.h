#pragma once
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/trigger_message.h"
#include "player_controls.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  struct PlayerStatus
  {
    int m_health{ 100 };
    float m_stamina{ 1.F };
    unsigned m_gore{};
    bool m_hasSaw{}, m_equipped{}, m_cutting{}, m_motorRunning{};
  };

  class Player final : public engine::game_ext::ModelEntity
  {
  public:
    Player( const std::shared_ptr< const engine::game::Model >& model,
            std::shared_ptr< const engine::game::Model > saw, glm::vec3 spawn,
            const PlayerInput& input, TriggerContextRegistry& contexts,
            Feedback& feedback );
    [[nodiscard]] auto status() const -> const PlayerStatus&
    {
      return m_status;
    }

  private:
    using Clip = std::uint32_t;
    struct Gaits
    {
      Clip m_idle, m_walk, m_jog, m_sprint, m_roll, m_step;
    };
    enum class Action : std::uint8_t
    {
      Free,
      Draw,
      Stow,
      Swing,
      Charge,
      Overhead,
      Blocked,
      Roll,
      Backstep,
      Fall
    };

  protected:
    auto update( double seconds, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;
    auto onTrigger(
        const std::vector< engine::game_ext::TriggerMessage >& messages,
        engine::game_ext::TriggerState newState ) -> void override;

  private:
    auto start( engine::game_ext::UpdateState& newState, Action action,
                Clip clip ) -> void;
    auto decide( engine::game_ext::UpdateState& newState, float dt ) -> void;
    auto charge( engine::game_ext::UpdateState& newState ) -> void;
    auto toggleSaw( engine::game_ext::UpdateState& newState ) -> void;
    auto evade( engine::game_ext::UpdateState& newState, float dt ) -> void;
    auto move( engine::game_ext::UpdateState& newState, glm::vec3 direction,
               float dt ) -> void;
    auto blade( engine::game_ext::UpdateState& newState ) -> void;
    auto stamina( float speed, float dt ) -> void;

    const PlayerInput& m_input;
    TriggerContextRegistry& m_contexts;
    Feedback& m_feedback;
    PlayerStatus m_status;
    const std::shared_ptr< const engine::game::Model > m_saw;
    const std::uint32_t m_grip;
    const Clip m_chain;
    engine::game_ext::CollisionShapeId m_bar{}, m_tip{};
    const Gaits m_free, m_carry;
    const Clip m_draw, m_stow, m_light, m_windup, m_heavy, m_guard, m_brace,
        m_block, m_fall;
    Action m_action{};
    float m_phase{}, m_guardTime{}, m_regenDelay{}, m_recoil{};
    struct Block
    {
      EntityId m_attacker;
      Deflected m_reply;
    };
    std::vector< Block > m_blocks;
    bool m_winded{}, m_released{};
    Cut m_queued{};
    float m_buffer{}, m_dodgeBuffer{};
    glm::vec2 m_dodgeDirection{};
    glm::vec3 m_escape{};
    int m_damage{};
    bool m_sparked{};
    Strike m_strike;
  };
}  // namespace chaingore
