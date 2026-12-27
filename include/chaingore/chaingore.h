#pragma once

#include <array>
#include <glm/ext/vector_float2.hpp>

#include "engine/game/game_interface.h"
#include "engine/game/world.h"

namespace engine::game
{
  class Camera;
  class Entity;
}

namespace chaingore
{
  class Chainsaw;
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
    auto updateCamera( engine::game::Camera& selected, glm::vec2 mouseDelta )
        -> void;

    engine::game::World m_world;

    // The three overview lenses share one orbit around the player.
    engine::game::Camera* m_orthographic{};
    engine::game::Camera* m_perspective{};
    engine::game::Camera* m_telephoto{};
    glm::vec2 m_orbit{ 0.0F };

    engine::game::Camera* m_thirdPerson{};
    engine::game::Entity* m_pivot{};
    glm::vec2 m_closeOrbit{ 0.0F };
    std::array< glm::vec2, 5 > m_mouseHistory{};

    // Player
    Player* m_player{};
    Chainsaw* m_chainsaw{};
    engine::game::Camera* m_camera{};
    bool m_walkHeld{};
    bool m_runHeld{};
    bool m_attackHeld{};
    bool m_attackQueued{};
    bool m_forward{};
    bool m_backward{};
    bool m_left{};
    bool m_right{};
    glm::vec2 m_arrowMovement{ 0.0F };
  };
}  // namespace chaingore
