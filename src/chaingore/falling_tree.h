#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <random>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/level.h"
#include "engine/game/material.h"
#include "engine/game/model.h"

namespace chaingore
{
  // Only the trunk blocks movement. Falling rotates around the actual root,
  // even when an asymmetric crown puts the model centre off the trunk axis.
  class FallingTree final : public Breakable
  {
  public:
    FallingTree( std::shared_ptr< const engine::game::Model > tree,
                 std::shared_ptr< const engine::game::Model > log,
                 std::shared_ptr< const engine::game::Model > bough,
                 std::shared_ptr< const engine::game::Material > bark,
                 glm::vec3 root, float yaw, glm::vec3 trunk,
                 Debris::Shards shards );
    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
              Debris& debris ) -> void override;
    auto advanceBreaks( engine::game::Level& level, Destruction& destruction,
                        float dt ) -> bool override;

  private:
    std::shared_ptr< const engine::game::Model > m_log;
    std::shared_ptr< const engine::game::Model > m_bough;
    std::shared_ptr< const engine::game::Material > m_bark;
    std::minstd_rand m_random;
    glm::vec3 m_root;
    float m_yaw;
    float m_fallYaw{};
    float m_time{};
    float m_fallDuration{};
    // Level owns the pieces. Only track them until they land.
    std::array< Breakable*, 4 > m_airborne{};
    auto splitTrunk( engine::game::Level& level, Debris& debris ) -> void;
    auto advancePieces( Destruction& destruction, float dt ) -> bool;
  };
}  // namespace chaingore
