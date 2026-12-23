#pragma once

#include <filesystem>
#include <memory>

#include "event_queue.h"
#include "input_processor.h"
#include "tools/asset_manager.h"
#include "tools/engine_tools.h"

namespace engine::game
{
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
  class Engine final
  {
  public:
    explicit Engine( std::filesystem::path assetRoot );
    ~Engine();

    // A null renderer permits simulation-only execution.
    auto run( std::unique_ptr< game::GameInterface > game,
              std::unique_ptr< renderer::RendererInterface > renderer ) -> void;
    auto setPaused( bool paused ) -> void;

  private:
    friend class platform::Platform;

    auto loop() -> bool;
    auto shutdown() -> void;

    bool m_terminationRequested{};
    tools::AssetManager m_assets;
    tools::EngineTools m_tools{ m_assets, m_terminationRequested };

    std::unique_ptr< game::GameInterface > m_game;
    std::unique_ptr< renderer::RendererInterface > m_renderer;

    InputQueue m_inputQueue;
    InputProcessor m_inputProcessor;
    EventQueue m_eventQueue;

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
