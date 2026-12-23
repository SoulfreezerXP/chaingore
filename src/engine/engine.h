#pragma once

#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <memory>

#include "event_queue.h"
#include "engine/game/engine_tools_interface.h"
#include "input_processor.h"
#include "tools/asset_manager.h"

namespace engine::game
{
  class AssetManagerInterface;
  class GameInterface;
}

namespace engine::renderer
{
  class RendererInterface;
}

namespace engine::platform
{
  class Platform;
}

namespace engine
{
  class Engine final : public game::EngineToolsInterface
  {
  public:
    explicit Engine( std::filesystem::path assetRoot );
    ~Engine() override;

    // Logical viewport size; zero if the drawing area is unavailable.
    [[nodiscard]] auto viewportDimensions() const -> glm::vec2 override;

    // A null renderer permits simulation-only execution.
    auto run( std::unique_ptr< game::GameInterface > game,
              std::unique_ptr< renderer::RendererInterface > renderer ) -> void;
    auto requestExit() -> void override;
    auto setPaused( bool paused ) -> void;

  private:
    friend class platform::Platform;

    [[nodiscard]] auto assets() -> game::AssetManagerInterface& override;
    auto loop() -> bool;
    auto shutdown() -> void;

    tools::AssetManager m_assets;

    std::unique_ptr< game::GameInterface > m_game;
    std::unique_ptr< renderer::RendererInterface > m_renderer;

    InputQueue m_inputQueue;
    InputProcessor m_inputProcessor;
    EventQueue m_eventQueue;

    bool m_terminationRequested{};
    bool m_paused{};

    double m_t{};
    double m_currentTime{};
    double m_accumulator{};

    double m_sampleStart{};
    unsigned int m_frames{};
    unsigned int m_ticks{};
    double m_tickSeconds{};
    double m_renderSeconds{};
  };
}  // namespace engine
