#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <variant>

#include "engine/game/entity_state.h"
#include "engine/game/trigger_context_registry.h"
#include "engine/game/trigger_message.h"

namespace chaingore
{
  using engine::game::EntityId;
  using engine::game::TriggerContextId;

  enum class Weapon : std::uint8_t
  {
    Hand,
    Saw,
    Cleaver
  };

  struct Attack
  {
    Weapon m_weapon;
    int m_damage;
    float m_impulse;
    glm::vec3 m_direction;
    EntityId m_attacker{};
  };

  struct Reward
  {
    unsigned m_gore;
    bool m_recovered{};
    glm::vec3 m_origin{};
  };
  struct PickUpWeapon
  {
  };
  struct Deflected
  {
    glm::vec3 m_impulse;
  };
  using TriggerContext =
      std::variant< Attack, Reward, PickUpWeapon, Deflected >;

  using TriggerContexts =
      engine::game::TriggerContextRegistry< TriggerContext >;
}  // namespace chaingore
