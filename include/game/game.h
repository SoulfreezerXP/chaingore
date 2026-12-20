#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "engine/camera.h"
#include "engine/game_interface.h"
#include "engine/level.h"
#include "engine/model.h"
#include "engine/model_entity.h"
#include "engine/texture.h"
#include "engine/world.h"

namespace game
{
  class Game final : public engine::GameInterface
  {
  public:
    auto initialize( engine::Engine& engine ) -> void override;
    auto update( double deltaTime, engine::EventQueue& eventQueue )
        -> void override;
    auto draw( engine::Renderer& renderer ) -> void override;
    auto terminate() -> void override;

  private:
    template< typename T = engine::ModelEntity >
    auto addModel( const engine::Model& model, glm::vec3 position,
                   glm::vec3 dimensions,
                   glm::vec3 rotation = glm::vec3{ 0.0F } ) -> T&;

    auto initializeTerrain() -> void;
    auto initializeHouse() -> void;
    auto addTree( glm::vec3 position ) -> void;
    auto drawHud( engine::Renderer& renderer ) const -> void;

    engine::Engine* m_engine{};
    engine::World m_world;
    engine::Level m_level;

    // Asset placeholders until the engine exposes a model loader.
    engine::Model m_groundModel;
    engine::Model m_playerModel;
    engine::Model m_floorModel;
    engine::Model m_wallSegmentModel;
    engine::Model m_longWallModel;
    engine::Model m_shortWallModel;
    engine::Model m_roofModel;
    engine::Model m_sofaModel;
    engine::Model m_vaseModel;
    engine::Model m_enemyModel;
    engine::Model m_tableModel;
    engine::Model m_cabinetModel;
    engine::Model m_bedModel;
    engine::Model m_treeModel;
    engine::Model m_stumpModel;
    engine::Model m_trunkModel;

    engine::Camera m_camera;
    std::vector< std::unique_ptr< engine::ModelEntity > > m_entities;
    engine::ModelEntity* m_player{};
    glm::vec3 m_movement{ 0.0F };
    float m_health{ 1.0F };
    bool m_inventoryVisible{ false };
    engine::Texture m_inventoryIcon{ 1U, 1U, { 255, 255, 255, 255 } };
  };
}  // namespace game
