#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game_interface.h"
#include "engine/world.h"

namespace engine
{
  class Camera;
}

namespace game
{
  class Player;

  // Used across translation units, including main.cpp.
  // NOLINTNEXTLINE(misc-use-internal-linkage)
  class Game final : public engine::GameInterface
  {
  public:
    auto initialize( engine::Engine& engine ) -> void override;
    auto saveOldStates() -> void override;
    auto update( engine::Engine& engine, double deltaTime,
                 engine::EventQueue& eventQueue )
        -> void override;
    auto draw( const engine::Engine& engine,
               engine::Renderer& renderer ) const -> void override;
    auto terminate() -> void override;

  private:
    engine::World m_world;

    // Player
    Player* m_player{};
    engine::Camera* m_camera{};
    glm::vec2 m_playerMovement{ 0.0F };
  };
}  // namespace game
