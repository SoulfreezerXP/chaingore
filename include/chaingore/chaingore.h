#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game/game_interface.h"
#include "engine/game/world.h"

namespace engine::game
{
  class Camera;
}

namespace chaingore
{
  class Player;

  // Used across translation units, including main.cpp.
  // NOLINTNEXTLINE(misc-use-internal-linkage)
  class ChainGore final : public engine::game::GameInterface
  {
  public:
    auto initialize( engine::game::GameContext& engine ) -> void override;
    auto saveOldStates() -> void override;
    auto update( engine::game::GameContext& engine, double deltaTime,
                 engine::game::EventReader& eventQueue )
        -> void override;
    auto draw( const engine::game::GameContext& engine,
               engine::game::RenderSubmission& renderer ) const -> void override;
    auto terminate() -> void override;

  private:
    engine::game::World m_world;

    // Player
    Player* m_player{};
    engine::game::Camera* m_camera{};
    glm::vec2 m_playerMovement{ 0.0F };
  };
}  // namespace chaingore
