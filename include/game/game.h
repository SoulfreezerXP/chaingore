#pragma once

#include <glm/ext/vector_float2.hpp>
#include <memory>

#include "engine/game_interface.h"
#include "engine/world.h"

namespace game
{
  class Player;

  // Used across translation units, including main.cpp.
  // NOLINTNEXTLINE(misc-use-internal-linkage)
  class Game final : public engine::GameInterface
  {
  public:
    auto initialize( engine::Engine& engine ) -> void override;
    auto update( engine::Engine& engine, double deltaTime,
                 engine::EventQueue& eventQueue )
        -> void override;
    auto draw( engine::Engine& engine, engine::Renderer& renderer )
        -> void override;
    auto terminate() -> void override;

  private:
    engine::World m_world;

    // Player
    std::weak_ptr< Player > m_player;
    glm::vec2 m_playerMovement{ 0.0F };
  };
}  // namespace game
