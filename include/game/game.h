#pragma once

#include "engine/camera.h"
#include "engine/game_interface.h"
#include "engine/level.h"
#include "engine/model.h"
#include "engine/model_entity.h"
#include "engine/world.h"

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
    // The model loader and level ownership are not implemented yet.
    engine::Model m_playerModel;
    engine::ModelEntity m_player{ m_playerModel };
    engine::Camera m_camera;
    engine::Level m_level;
    engine::World m_world;
    engine::Engine* m_engine{};
  };
}  // namespace game
