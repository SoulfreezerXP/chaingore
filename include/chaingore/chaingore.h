#pragma once

#include <array>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "chaingore/destructible.h"
#include "chaingore/hud.h"
#include "chaingore/loading_screen.h"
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
  class District;
  class Player;

  // Used across translation units, including main.cpp.
  // NOLINTNEXTLINE(misc-use-internal-linkage)
  class ChainGore final : public engine::game::GameInterface
  {
  public:
    ChainGore();
    ~ChainGore() override;

    auto initialize( engine::game::EngineToolsInterface& tools ) -> void override;
    auto update( engine::game::EngineToolsInterface& tools, double deltaTime,
                 engine::game::EventReaderInterface& eventReader )
        -> void override;
    auto draw( const engine::game::EngineToolsInterface& tools,
               engine::game::RenderSubmissionInterface& renderer ) const -> void override;
    auto terminate() -> void override;

  private:
    auto prepareLevel( engine::game::EngineToolsInterface& tools ) -> void;
    auto updateCamera( engine::game::Camera& selected, glm::vec2 mouseDelta )
        -> void;

    // Camera relative to the player. The ISO cutaway uses no sight line.
    std::optional< glm::vec3 > m_viewOffset;
    bool m_fadeRoofs{ true };
    engine::game::World m_world;
    Hud m_hud;
    std::optional< LoadingScreen > m_loading;
    std::unique_ptr< District > m_district;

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
    Destruction m_destruction;
    engine::game::Camera* m_camera{};
    bool m_walkHeld{};
    bool m_rHeld{};
    bool m_leftShiftHeld{};
    bool m_rightShiftHeld{};
    bool m_spaceHeld{};
    bool m_mouseHeld{};
    bool m_attackQueued{};
    bool m_forward{};
    bool m_backward{};
    bool m_left{};
    bool m_right{};
    glm::vec2 m_arrowMovement{ 0.0F };
  };
}  // namespace chaingore
