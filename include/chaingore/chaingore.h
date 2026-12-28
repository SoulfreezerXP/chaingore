#pragma once

#include <array>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "chaingore/destructible.h"
#include "chaingore/hud.h"
#include "chaingore/level_sounds.h"
#include "chaingore/loading_screen.h"
#include "chaingore/start_screen.h"
#include "engine/game/game_interface.h"
#include "engine/game/world.h"

namespace engine::game
{
  class AssetManagerInterface;
  class Camera;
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
    [[nodiscard]] auto loadNextBatch(
        engine::game::EngineToolsInterface& tools ) -> float;
    auto prepareLevel( engine::game::AssetManagerInterface& assetManager,
                       const LevelSounds& sounds )
        -> void;
    auto resetInput() -> void;
    auto updateCamera( engine::game::Camera& selected, glm::vec2 mouseDelta )
        -> void;

    // Camera relative to the player. The ISO cutaway uses no sight line.
    std::optional< glm::vec3 > m_viewOffset;
    bool m_fadeRoofs{ true };
    std::optional< LevelSounds > m_levelSounds;
    engine::game::World m_world;
    Hud m_hud;
    std::optional< StartScreen > m_startScreen;
    std::optional< LoadingScreen > m_loadingScreen;
    std::unique_ptr< District > m_district;

    // The three overview lenses share one orbit around the player.
    engine::game::Camera* m_orthographicCamera{};
    engine::game::Camera* m_perspectiveCamera{};
    engine::game::Camera* m_telephotoCamera{};
    glm::vec2 m_orbit{ 0.0F };

    engine::game::Camera* m_thirdPersonCamera{};
    glm::vec2 m_closeOrbit{ 0.0F };
    std::array< glm::vec2, 5 > m_mouseDeltaHistory{};

    // Player
    Player* m_player{};
    Chainsaw* m_chainsaw{};
    Destruction m_destruction;
    engine::game::Camera* m_activeCamera{};
    bool m_walkHeld{};
    bool m_rKeyHeld{};
    bool m_leftShiftHeld{};
    bool m_rightShiftHeld{};
    bool m_spaceKeyHeld{};
    bool m_leftMouseButtonHeld{};
    bool m_attackQueued{};
    bool m_forwardHeld{};
    bool m_backwardHeld{};
    bool m_leftHeld{};
    bool m_rightHeld{};
    glm::vec2 m_arrowMovement{ 0.0F };
  };
}  // namespace chaingore
