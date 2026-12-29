#pragma once

#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <string_view>

#include "chaingore/combat.h"
#include "chaingore/gore_balance.h"
#include "chaingore/inventory.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"

namespace engine::game
{
  struct Model;
  class ModelEntity;
}  // namespace engine::game

namespace chaingore
{
  class Player : public engine::game::CollidableModelEntity
  {
  public:
    explicit Player( std::shared_ptr< const engine::game::Model > model );

    auto setWalkSpeed( float speed ) -> void;
    auto setWalkAcceleration( float acceleration ) -> void;

    // Horizontal input: +X right, second component forward (-Z).
    // An explicit yaw keeps the body facing that heading even at rest.
    auto setWalkDirection( glm::vec2 direction,
                           std::optional< float > facingYaw = std::nullopt ) -> void;

    [[nodiscard]] auto gore() -> GoreBalance&
    {
      return m_gore;
    }
    [[nodiscard]] auto inventory() const -> const Inventory&
    {
      return m_inventory;
    }
    [[nodiscard]] auto hasChainsaw() const -> bool;
    auto equipChainsaw() -> void;
    [[nodiscard]] auto health() const -> const Combatant&
    {
      return m_body;
    }
    [[nodiscard]] auto woundFlash() const -> float
    {
      return m_wound;
    }
    [[nodiscard]] auto guardShape( int damage, glm::vec3 direction ) const
        -> std::optional< engine::game::CollisionShape >;
    [[nodiscard]] auto takeHit( int damage, glm::vec3 direction, float push )
        -> HitResult;
    [[nodiscard]] auto canStartAction() const -> bool;
    auto evade() -> void;
    auto guard( bool held, float dt ) -> void;
    auto toggleChainsaw() -> void;
    [[nodiscard]] auto trySwing( Attack attack ) -> bool;
    // Returns true once, on release at full charge.
    [[nodiscard]] auto updateHeavyAttack( bool held ) -> bool;
    [[nodiscard]] auto bladeDamage() const -> int;
    [[nodiscard]] auto isChainsawReady() const -> bool
    {
      return m_chainsawInHands && !isDrawing();
    }
    [[nodiscard]] auto isDrawing() const -> bool
    {
      return activeOverlayName() == "Draw";
    }
    [[nodiscard]] auto isSwinging() const -> bool;
    [[nodiscard]] auto stamina() const -> float
    {
      return m_stamina;
    }
    [[nodiscard]] auto canSprint() const -> bool
    {
      return !m_winded && m_stamina > 0.F;
    }
    auto placeChainsaw( engine::game::ModelEntity& chainsaw ) const -> void;
    auto update( double deltaTime ) -> void override;

  private:
    [[nodiscard]] auto guardingAgainst( glm::vec3 direction ) const -> bool;
    auto startAction( std::string_view clip, float blendSeconds = .06F )
        -> void;
    [[nodiscard]] auto evading() const -> bool;
    auto moveEvasion( float dt ) -> void;
    auto setGait( std::string_view freeLoop, std::string_view carryLoop,
                  float blendSeconds, float playbackSpeed ) -> void;

    std::size_t m_gripBoneIndex{};
    std::string_view m_freeLoop{ "Idle_Loop" };
    std::string_view m_carryLoop{ "Carry_Idle" };
    Inventory m_inventory;
    GoreBalance m_gore;
    Combatant m_body{ 100 };
    float m_wound{};
    bool m_chainsawInHands{};
    float m_guardTime{};
    float m_actionPhase{};
    float m_actionDuration{};
    bool m_releasedHeavy{};
    int m_heavyDamage{};
    glm::vec2 m_evadeDirection{};
    float m_stamina{ 1.F };
    bool m_winded{};
    float m_recoveryDelay{};
    float m_walkSpeed{ 0.0F };
    float m_walkAcceleration{ 0.0F };
    glm::vec2 m_walkDirection{ 0.0F };
    std::optional< float > m_facingYaw;
  };
}  // namespace chaingore
