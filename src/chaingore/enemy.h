#pragma once
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <vector>

#include "combat.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  struct Patrol
  {
    glm::vec3 m_home;
    glm::vec3 m_end;
    float m_pace{ 1.F };
  };

  struct Encounter
  {
    TriggerContextRegistry& m_contexts;
    Feedback& m_feedback;
    EntityId m_player;
  };

  class Enemy : public engine::game_ext::ModelEntity
  {
  public:
    [[nodiscard]] auto health() const -> int
    {
      return m_health;
    }
    [[nodiscard]] auto healthFraction() const -> float
    {
      return static_cast< float >( m_health ) /
             static_cast< float >( m_behaviour.m_health );
    }
    [[nodiscard]] auto engaged() const -> bool
    {
      return m_engaged;
    }

  protected:
    struct Behaviour
    {
      int m_health;
      unsigned m_reward;
      float m_range;
      float m_reach;
      float m_stride;
      float m_rest;
    };
    struct Blow
    {
      std::uint32_t m_clip;
      Weapon m_weapon;
      float m_open;
      float m_close;
      int m_damage;
      float m_impulse;
      bool m_groundImpact{};
    };
    Enemy( const std::shared_ptr< const engine::game::Model >& model,
           Encounter encounter, Patrol patrol, Behaviour behaviour,
           float mass );
    virtual auto chooseBlow() -> Blow = 0;
    virtual auto approach( engine::game_ext::UpdateState& newState,
                           float distance ) -> float;
    virtual auto strikingShape( engine::game_ext::UpdateState& newState )
        -> engine::game_ext::CollisionShapeId = 0;

    auto update( double deltaTime, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;
    auto onTrigger(
        const std::vector< engine::game_ext::TriggerMessage >& messages,
        engine::game_ext::TriggerState newState ) -> void override;

  private:
    auto pursue( float dt, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void;

    Encounter m_encounter;
    Patrol m_patrol;
    Behaviour m_behaviour;
    int m_health;
    const std::uint32_t m_idle, m_walk, m_fall;
    bool m_engaged{}, m_returning{};
    float m_rest{}, m_stagger{};
    EntityId m_killer{};
    std::optional< Blow > m_blow;
    Strike m_strike;
  };
}  // namespace chaingore
