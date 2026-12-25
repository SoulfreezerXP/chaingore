#pragma once

#include <array>
#include <glm/ext/vector_float2.hpp>

#include "engine/game/game_interface.h"
#include "engine/game/world.h"

namespace engine::game
{
  class Camera;
  class Light;
}

namespace chaingore
{
  class Player;

  // Used across translation units, including main.cpp.
  // NOLINTNEXTLINE(misc-use-internal-linkage)
  class ChainGore final : public engine::game::GameInterface
  {
  public:
    auto initialize( engine::game::EngineToolsInterface& tools ) -> void override;
    auto update( engine::game::EngineToolsInterface& tools, double deltaTime,
                 engine::game::EventReaderInterface& eventQueue )
        -> void override;
    auto draw( const engine::game::EngineToolsInterface& tools,
               engine::game::RenderSubmissionInterface& renderer ) const -> void override;
    auto terminate() -> void override;

  private:
    engine::game::World m_world;

    // Non-owning references for the reference level's lighting comparison.
    std::array< engine::game::Light*, 2 > m_houseLights{};

    // Player
    Player* m_player{};
    engine::game::Camera* m_camera{};
    glm::vec2 m_playerMovement{ 0.0F };
  };
}  // namespace chaingore
