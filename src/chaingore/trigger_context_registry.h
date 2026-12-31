#pragma once
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <unordered_map>
#include <variant>
#include <vector>

#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game_ext
{
  class Level;
}

namespace chaingore
{
  using engine::game_ext::EntityId;
  using engine::game_ext::TriggerContextId;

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
  };

  struct Reward
  {
    unsigned m_gore;
    bool m_recovered{};
    glm::vec3 m_origin{};
  };
  struct PickUpSaw
  {
  };
  struct Deflected
  {
    glm::vec3 m_impulse;
  };
  using TriggerContext = std::variant< Attack, Reward, PickUpSaw, Deflected >;

  // One owner per playable level. Context IDs never refer to a different
  // attack after expiry, even if an old render snapshot still contains one.
  class TriggerContextRegistry
  {
  public:
    [[nodiscard]] auto registerContext( TriggerContext context )
        -> TriggerContextId;
    [[nodiscard]] auto getContext( TriggerContextId id ) const
        -> const TriggerContext&;
    // One swing may touch many body parts and several different targets.
    auto claimHit( TriggerContextId id, EntityId target ) -> bool;
    auto release( TriggerContextId id ) -> void;
    auto send( const engine::game_ext::Level& level, EntityId recipient,
               TriggerContext context ) -> void;
    auto finishTick() -> void;

  private:
    struct Entry
    {
      TriggerContext m_context;
      std::vector< EntityId > m_hit{};
    };
    TriggerContextId m_next{ 1 };
    std::unordered_map< TriggerContextId, Entry > m_entries;
    std::vector< TriggerContextId > m_retired;
  };
}  // namespace chaingore
