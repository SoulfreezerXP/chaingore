#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/vec2.hpp>
#include <span>

#include "engine/AnimationContainer.h"
#include "engine/GameObject.h"
#include "engine/RenderQueue.h"

namespace game
{
class Player final : public engine::GameObject
{
public:
  static constexpr std::size_t kId = 1;
  static constexpr std::uint32_t kMove = 1;
  static constexpr std::array<engine::FrameID, 3> kFrameIds{
      "player.idle", "player.walk.0", "player.walk.1" };

  Player();
  auto initialize() -> void override;
  auto addCommand( const engine::Command& command ) -> void override;
  auto update( double deltaTime ) -> void override;
  auto draw( engine::RenderQueue& renderQueue, double alpha ) -> void override;

private:
  glm::dvec2 m_direction{};
  engine::AnimationContainer m_animation{ std::span{ kFrameIds }.subspan( 1 ),
                                          0.15 };
};
}  // namespace game
