#pragma once

#include "engine/game_interface.h"

namespace game
{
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
  };
}  // namespace game
