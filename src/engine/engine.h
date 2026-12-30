#pragma once

#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <memory>

#include "debug_keys.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/event.h"
#include "engine/renderer/collision_debug.h"
#include "engine/renderer/performance_metrics.h"
#include "tools/asset_manager.h"
#include "tools/event_queue.h"
#include "tools/input_processor.h"
#include "tools/sound_engine.h"

namespace engine::game
{
  class AssetManagerInterface;
  class GameInterface;
  class SoundEngineInterface;
}

namespace engine::renderer
{
  class RendererInterface;
}

namespace engine
{
  class Engine final : public game::EngineToolsInterface
  {
  public:
    explicit Engine( std::filesystem::path assetRoot );
    ~Engine() override;

    [[nodiscard]] auto assetManager() -> game::AssetManagerInterface& override;
    [[nodiscard]] auto soundEngine() -> game::SoundEngineInterface& override;
    [[nodiscard]] auto viewportDimensions() const -> glm::vec2 override;
    auto setMouseMode( game::MouseMode mode ) -> void override;
    auto requestFullscreen() -> void override;
    auto requestExit() -> void override;

    // Configure shortcuts before run(). By default no keys are reserved.
    auto setDebugKeys( DebugKeys keys ) -> void;

    // A null renderer permits simulation-only execution.
    auto run( std::unique_ptr< game::GameInterface > game,
              std::unique_ptr< renderer::RendererInterface > renderer ) -> void;
    auto setPaused( bool paused ) -> void;

    // Called by the platform with the display timestamp in seconds.
    [[nodiscard]] auto processFrame( double frameTime ) -> bool;

  private:
    auto processInput( double tickStartMs ) -> void;
    auto releaseResources() -> void;
    auto shutdown() -> void;

    bool m_terminationRequested{};
    std::shared_ptr< tools::ResourceReleaseQueue > m_resourceReleaseQueue;
    tools::AssetManager m_assetManager;
    tools::SoundEngine m_soundEngine;

    std::unique_ptr< game::GameInterface > m_game;
    std::unique_ptr< renderer::RendererInterface > m_renderer;

    tools::InputQueue m_inputQueue;
    tools::InputProcessor m_inputProcessor;
    tools::EventQueue m_eventQueue;
    DebugKeys m_debugKeys;
    renderer::CollisionDebug m_collisionDebug;

    bool m_paused{};

    double m_simulationTime{};
    double m_lastFrameTime{};
    double m_tickAccumulator{};

    renderer::PerformanceMetrics m_metrics;
    double m_sampleStartTime{};
    unsigned int m_frameCount{};
    unsigned int m_tickCount{};
    double m_tickSeconds{};
    double m_renderSeconds{};
  };
}  // namespace engine
