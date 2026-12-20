#pragma once

#include <glm/ext/vector_float3.hpp>

#include "engine/game_interface.h"
#include "engine/level.h"

namespace engine
{
  class ModelEntity;
}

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
    engine::Level m_level;
    engine::ModelEntity* m_player{};
    glm::vec3 m_movement{ 0.0F };
  };
}  // namespace game
