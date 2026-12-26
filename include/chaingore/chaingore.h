#pragma once

#include <glm/ext/vector_float2.hpp>
#include <string_view>

#include "engine/game/game_interface.h"
#include "engine/game/world.h"

namespace engine::game
{
  class Camera;
  class ModelEntity;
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

    // Player
    Player* m_player{};
    engine::game::ModelEntity* m_chainsaw{};
    engine::game::Camera* m_camera{};
    bool m_walkHeld{};
    bool m_runHeld{};
    bool m_extended{};
    float m_chainSpeed{};
    bool m_attackHeld{};
    bool m_attackQueued{};
    std::string_view m_motorLoop{};
    glm::vec2 m_playerMovement{ 0.0F };
  };
}  // namespace chaingore
