#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "chaingore/combat.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/level_sounds.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "gore.h"
#include "melee.h"

namespace chaingore
{
  class Player;

  struct ShamblerProfile
  {
    // Metres travelled in one cycle of the corresponding animation.
    float m_walkStride{ .84F };
    float m_runStride{};
    float m_followRange{ 7.5F };
    int m_health{ 20 };
    std::uint32_t m_reward{ 25 };
    float m_reach{ 1.0F };
    float m_spacing{};
    float m_recovery{ .23F };
    float m_push{ .16F };
    float m_recoil{ .18F };
    MeleeAttack m_attack{ .m_clip = "Swipe",
                          .m_collisionShapeName = "Hand_R",
                          .m_open = .44F,
                          .m_close = .62F,
                          .m_damage = 50 };
    std::optional< MeleeAttack > m_alternate;
    std::string_view m_flinch{};
    engine::game::ParticleEmitter* m_groundImpact{};
    engine::game::ParticleEmitter* m_guardSparks{};
  };

  class Shambler final : public engine::game::ModelEntity,
                         public Destructible
  {
  public:
    Shambler( std::shared_ptr< const engine::game::Model > model, Gore gore,
              const LevelSounds& sounds, Player& player, glm::vec3 home,
              glm::vec3 destination, float pace, ShamblerProfile profile = {} );
    [[nodiscard]] auto health() const -> const Combatant&
    {
      return m_body;
    }
    [[nodiscard]] auto engaged() const -> bool
    {
      return m_body.alive() && m_approaching;
    }
    auto equip( engine::game::ModelEntity& weapon, std::string_view socket )
        -> void;
    auto update( double deltaTime ) -> void override;
    [[nodiscard]] auto trace( const Cut& cut ) const
        -> std::optional< Contact > override;
    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
              Debris& debris ) -> void override;
    auto advanceBreaks( engine::game::Level& level, Destruction& destruction,
                        float dt ) -> bool override;

  private:
    struct Attachment
    {
      engine::game::ModelEntity* m_weapon;
      std::size_t m_socketBoneIndex;
    };
    std::vector< Attachment > m_equipment;
    auto placeEquipment() const -> void;
    auto advance( double deltaTime ) -> void;
    auto beginAttack() -> void;
    auto advanceAttack( MeleeSwing& swing, float dt ) -> void;
    auto strike( glm::vec3 contact, int damage ) -> void;
    [[nodiscard]] auto clearToPlayer() const -> bool;
    Gore m_gore;
    const LevelSounds& m_sounds;
    Player& m_player;
    ShamblerProfile m_profile;
    Combatant m_body;
    glm::vec3 m_home;
    glm::vec3 m_destination;
    float m_pace;
    float m_walkSpeed;
    float m_runSpeed;
    std::optional< MeleeSwing > m_swing;
    float m_dustIn{};
    float m_rebound{};
    float m_backstepTime{};
    float m_cooldown{};
    bool m_alternate{};
    std::uint64_t m_lastSwing{};
    float m_detourTime{};
    float m_detourYaw{};
    float m_fallTime{};
    bool m_approaching{};
    bool m_running{};
  };
}  // namespace chaingore
