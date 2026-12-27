#pragma once

#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <optional>
#include <string_view>

#include "engine/game/collidable_model_entity.h"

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

    auto toggleChainsaw() -> void;
    [[nodiscard]] auto trySwing() -> bool;
    [[nodiscard]] auto isChainsawReady() const -> bool
    {
      return m_chainsawInHands && activeOverlayName().empty();
    }
    [[nodiscard]] auto isSwinging() const -> bool;
    [[nodiscard]] auto stamina() const -> float
    {
      return m_stamina;
    }
    auto placeChainsaw( engine::game::ModelEntity& chainsaw ) const -> void;
    auto update( double deltaTime ) -> void override;

  private:
    auto setGait( std::string_view freeLoop, std::string_view carryLoop,
                  float blendSeconds, float playbackSpeed ) -> void;

    std::size_t m_gripBoneIndex{};
    std::string_view m_freeLoop{ "Idle_Loop" };
    std::string_view m_carryLoop{ "Carry_Idle" };
    bool m_chainsawInHands{};
    float m_stamina{ 1.F };
    float m_recoveryDelay{};
    float m_walkSpeed{ 0.0F };
    float m_walkAcceleration{ 0.0F };
    glm::vec2 m_walkDirection{ 0.0F };
    std::optional< float > m_facingYaw;
  };
}  // namespace chaingore
