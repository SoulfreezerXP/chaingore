#pragma once

#include <array>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "chaingore/combat.h"
#include "chaingore/defeat_screen.h"
#include "chaingore/destructible.h"
#include "chaingore/gamepad_controls.h"
#include "chaingore/gore_balance.h"
#include "chaingore/gore_flow.h"
#include "chaingore/hud.h"
#include "chaingore/level_sounds.h"
#include "chaingore/loading_screen.h"
#include "chaingore/start_screen.h"
#include "chaingore/targeting.h"
#include "engine/game/game_interface.h"
#include "engine/game/world.h"

namespace engine::game
{
  class AssetManagerInterface;
  class Camera;
  class Entity;
  struct Event;
}

namespace chaingore
{
  class Chainsaw;
  class District;
  class Player;
  class Shambler;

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
    [[nodiscard]] auto readEvent( engine::game::EventReaderInterface& reader,
                                  engine::game::EngineToolsInterface& tools,
                                  engine::game::Event& event ) -> bool;
    [[nodiscard]] auto gamepadActive() const -> bool
    {
      return m_gamepadSelected && m_pad.connected();
    }
    auto handleGamepad( const Targeting::View& view, const LevelSounds& sounds,
                        bool& resetView ) -> void;
    auto queueAttack( Attack attack ) -> void;
    auto dodgeButton( bool pressed ) -> void;
    auto resetInput() -> void;
    auto resetLevel() -> void;
    auto updateDefeat( engine::game::EngineToolsInterface& tools,
                       double deltaTime,
                       engine::game::EventReaderInterface& events ) -> void;
    [[nodiscard]] auto canPickUp() const -> bool;
    auto interact( const LevelSounds& sounds ) -> void;
    [[nodiscard]] auto movementInput() const -> glm::vec2;
    auto updateMovement() -> void;
    auto updateCombat( const LevelSounds& sounds, float dt ) -> void;
    auto updateFocusCamera( float dt ) -> void;
    auto updateCamera( engine::game::Camera& selected, glm::vec2 orbitDelta )
        -> void;

    // Camera relative to the player. The ISO cutaway uses no sight line.
    std::optional< glm::vec3 > m_viewOffset;
    bool m_fadeRoofs{ true };
    std::optional< LevelSounds > m_levelSounds;
    engine::game::World m_world;
    Hud m_hud;
    GoreRecovery m_recovery;
    GoreFlow m_goreFlow;
    std::optional< StartScreen > m_startScreen;
    std::optional< LoadingScreen > m_loadingScreen;
    std::optional< DefeatScreen > m_defeat;
    Targeting m_focus;
    const Shambler* m_boss{};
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
    engine::game::Entity* m_sawMarker{};
    Destruction m_destruction;
    engine::game::Camera* m_activeCamera{};
    GamepadControls m_pad;
    bool m_gamepadSelected{};
    bool m_walkHeld{};
    bool m_rKeyHeld{};
    bool m_leftShiftHeld{};
    bool m_rightShiftHeld{};
    bool m_dodgeHeld{};
    std::optional< Attack > m_mouseAttack;
    bool m_rightMouseButtonHeld{};
    float m_dodgeSeconds{};
    glm::vec2 m_tapDirection{};
    std::optional< glm::vec2 > m_evadeQueued;
    float m_evadeRemaining{};
    std::optional< Attack > m_attackQueued;
    float m_attackRemaining{};
    bool m_forwardHeld{};
    bool m_backwardHeld{};
    bool m_leftHeld{};
    bool m_rightHeld{};
    glm::vec2 m_arrowMovement{ 0.0F };
  };
}  // namespace chaingore
