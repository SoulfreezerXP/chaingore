#pragma once

#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <memory>

#include "engine/game/engine_tools_interface.h"
#include "tools/asset_manager.h"
#include "tools/event_queue.h"
#include "tools/input_processor.h"
#include "tools/sound_manager.h"

namespace engine::game
{
  class AssetManagerInterface;
  class GameInterface;
  class SoundManagerInterface;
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

    [[nodiscard]] auto assetManager() -> game::AssetManagerInterface& override;
    [[nodiscard]] auto sounds() -> game::SoundManagerInterface& override;
    [[nodiscard]] auto viewportDimensions() const -> glm::vec2 override;
    auto requestExit() -> void override;

    // A null renderer permits simulation-only execution.
    auto run( std::unique_ptr< game::GameInterface > game,
              std::unique_ptr< renderer::RendererInterface > renderer ) -> void;
    auto setPaused( bool paused ) -> void;

  private:
    friend class platform::Platform;

    auto loop( double frameTime ) -> bool;
    auto releaseResources() -> void;
    auto shutdown() -> void;

    bool m_terminationRequested{};
    std::shared_ptr< tools::ResourceReleaseQueue > m_releases;
    tools::AssetManager m_assets;
    tools::SoundManager m_sounds;

    std::unique_ptr< game::GameInterface > m_game;
    std::unique_ptr< renderer::RendererInterface > m_renderer;

    tools::InputQueue m_inputQueue;
    tools::InputProcessor m_inputProcessor;
    tools::EventQueue m_eventQueue;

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
