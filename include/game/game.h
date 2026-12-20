#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game_interface.h"

namespace game
{
  class Player;

  class Game final : public engine::GameInterface
  {
  public:
    auto initialize( engine::Engine& engine ) -> void override;
    auto update( double deltaTime, engine::EventQueue& eventQueue )
        -> void override;
    auto draw( engine::Renderer& renderer ) -> void override;
    auto terminate() -> void override;

  private:
    engine::Engine* m_engine{};
    Player* m_player{};
    glm::vec2 m_movement{ 0.0F };
  };
}  // namespace game
