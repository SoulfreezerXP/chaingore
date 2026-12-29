#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "gore.h"

namespace chaingore
{
  class Player;

  // Distances travelled in one complete in-place cycle, in metres.
  struct ShamblerProfile
  {
    glm::vec3 m_body{ .52F, 1.63F, .46F };
    float m_walkStride{ .84F };
    float m_runStride{};
    float m_followRange{ 7.5F };
    int m_recoils{};
  };

  class Shambler final : public engine::game::CollidableModelEntity,
                         public Destructible
  {
  public:
    Shambler( std::shared_ptr< const engine::game::Model > model, Gore gore,
              const Player& player, glm::vec3 home, glm::vec3 destination,
              float pace, ShamblerProfile profile = {} );
    auto update( double deltaTime ) -> void override;
    [[nodiscard]] auto trace( glm::vec3 base, glm::vec3 tip,
                              float radius ) const
        -> std::optional< Contact > override;
    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
              Debris& debris ) -> void override;
    auto advanceBreaks( engine::game::Level& level, Destruction& destruction,
                        float dt ) -> bool override;

  private:
    Gore m_gore;
    const Player& m_player;
    glm::vec3 m_home;
    glm::vec3 m_destination;
    float m_pace;
    float m_walkSpeed;
    float m_runSpeed;
    float m_followRange;
    int m_recoils;
    std::uint64_t m_lastSwing{};
    float m_detourTime{};
    float m_detourYaw{};
    float m_fallTime{};
    bool m_approaching{};
    bool m_running{};
  };
}  // namespace chaingore
