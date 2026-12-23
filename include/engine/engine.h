#pragma once

#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>
#include <vector>

#include "engine/event_queue.h"
#include "engine/game/game_context.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/input_processor.h"
#include "engine/model_loader.h"

namespace engine::game
{
  class GameInterface;
  struct Material;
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
  class Engine final : public game::GameContext
  {
  public:
    explicit Engine( std::filesystem::path assetRoot );
    ~Engine() override;

    // Logical viewport size; zero if the drawing area is unavailable.
    [[nodiscard]] auto viewportDimensions() const -> glm::vec2 override;

    auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const game::Material > override;
    auto loadModel( std::string_view id ) -> std::shared_ptr< const game::Model > override;
    auto createModel( std::string_view id, game::ModelShape shape,
                      glm::vec3 dimensions,
                      std::shared_ptr< const game::Material > material )
        -> std::shared_ptr< const game::Model > override;

    // A null renderer permits simulation-only execution.
    auto run( std::unique_ptr< game::GameInterface > game,
              std::unique_ptr< renderer::RendererInterface > renderer ) -> void;
    auto terminate() -> void override;
    auto setPaused( bool paused ) -> void;

  private:
    friend class platform::Platform;

    auto loop() -> bool;
    auto shutdown() -> void;

    ModelLoader m_modelLoader;
    std::vector< std::shared_ptr< const game::Model > > m_models;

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
