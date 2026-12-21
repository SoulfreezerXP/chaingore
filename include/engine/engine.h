#pragma once

#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>
#include <vector>

#include "engine/event_queue.h"
#include "engine/input_processor.h"
#include "engine/model.h"
#include "engine/model_creator.h"
#include "engine/model_loader.h"

namespace engine
{
  class GameInterface;
  struct Material;
  class Renderer;

  class Engine
  {
  public:
    explicit Engine( std::filesystem::path assetRoot );
    ~Engine();

    // Logical viewport size; zero if the drawing area is unavailable.
    [[nodiscard]] auto viewportDimensions() const -> glm::vec2;

    auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const Material >;
    auto loadModel( std::string_view id ) -> std::shared_ptr< const Model >;
    auto createModel( std::string_view id, ModelShape shape,
                      glm::vec3 dimensions,
                      std::shared_ptr< const Material > material )
        -> std::shared_ptr< const Model >;

    // A null renderer permits simulation-only execution.
    auto run( std::unique_ptr< GameInterface > game,
              std::unique_ptr< Renderer > renderer ) -> void;
    auto terminate() -> void;
    auto setPaused( bool paused ) -> void;

  private:
    friend class Platform;

    auto loop() -> bool;
    auto shutdown() -> void;

    ModelLoader m_modelLoader;
    std::vector< std::shared_ptr< const Model > > m_models;

    std::unique_ptr< GameInterface > m_game;
    std::unique_ptr< Renderer > m_renderer;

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
