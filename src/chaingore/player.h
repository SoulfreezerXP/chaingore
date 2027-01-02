#pragma once
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "engine/game/entity_state.h"
#include "engine/game/model_entity.h"
#include "engine/game/trigger_message.h"
#include "player_controls.h"
#include "trigger_context.h"

namespace chaingore
{
  class WeaponEntity;
  struct PlayerStatus
  {
    static constexpr float maxStamina = 2.F;
    int m_health{ 100 };
    float m_stamina{ maxStamina };
    unsigned m_gore{};
    bool m_hasSaw{}, m_equipped{}, m_cutting{}, m_motorRunning{};
  };

  class Player final : public engine::game::ModelEntity
  {
  public:
    [[nodiscard]] auto pickup() const -> EntityId
    {
      return m_pickup;
    }
    auto equip( engine::game::Level& level, WeaponEntity& weapon ) -> void;
    auto dropWeapon( engine::game::Level& level ) -> WeaponEntity&;
    Player( const std::shared_ptr< const engine::game::Model >& model,
            glm::vec3 spawn, const PlayerInput& input,
            TriggerContexts& contexts, Feedback& feedback );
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
    auto update( double seconds, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;
    auto onTrigger( const std::vector< engine::game::TriggerMessage >& messages,
                    engine::game::TriggerState newState ) -> void override;

  private:
    auto start( engine::game::UpdateState& newState, Action action, Clip clip )
        -> void;
    auto decide( engine::game::UpdateState& newState, float dt ) -> void;
    auto charge( engine::game::UpdateState& newState ) -> void;
    auto toggleSaw( engine::game::UpdateState& newState ) -> void;
    auto evade( engine::game::UpdateState& newState, float dt ) -> void;
    auto move( engine::game::UpdateState& newState, glm::vec3 direction,
               float dt ) -> void;
    auto blade( engine::game::UpdateState& newState ) -> void;
    auto stamina( float speed, float dt ) -> void;

    const PlayerInput& m_input;
    TriggerContexts& m_contexts;
    Feedback& m_feedback;
    PlayerStatus m_status;
    WeaponEntity* m_weapon{};
    EntityId m_pickup{};
    const std::uint32_t m_grip;
    bool m_drawPending{};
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
  };
}  // namespace chaingore
