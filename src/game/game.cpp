#include "game/game.h"

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

#include "engine/component_destructible.h"
#include "engine/compound_destructible.h"
#include "engine/contour_destructible.h"
#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/material.h"
#include "engine/material_layer.h"
#include "engine/model.h"
#include "engine/model_entity.h"
#include "engine/model_extender.h"
#include "engine/renderer.h"
#include "engine/shatter_destructible.h"
#include "engine/skeletal_destructible.h"
#include "engine/texture.h"
#include "game/terrain_overlay_painter.h"

namespace game
{
  template< typename T >
  auto Game::addModel( const engine::Model& model, glm::vec3 position,
                       glm::vec3 dimensions, glm::vec3 rotation ) -> T&
  {
    auto entity = std::make_unique< T >( model );
    entity->setPosition( position );
    entity->setDimensions( dimensions );
    entity->setRotation( rotation );
    auto& result = *entity;
    m_entities.push_back( std::move( entity ) );
    m_level.add( result );
    return result;
  }

  auto Game::initialize( engine::Engine& engine ) -> void
  {
    m_engine = &engine;
    m_engine->add( m_world );
    m_engine->setActiveWorld( m_world );
    m_world.add( m_level );
    m_world.setActiveLevel( m_level );

    initializeTerrain();
    initializeHouse();
    addTree( { 18.0F, 29.0F, 0.0F } );
    addTree( { 40.0F, 34.0F, 0.0F } );
    addTree( { 42.0F, 25.0F, 0.0F } );

    m_player = &addModel( m_playerModel, { 20.0F, 21.0F, 0.0F },
                          { 0.6F, 0.6F, 1.8F } );
    m_player->setMass( 80.0F );

    addModel< engine::SkeletalDestructible >(
        m_enemyModel, { 35.0F, 24.0F, 0.0F }, { 0.6F, 0.6F, 1.8F } );

    m_camera.setPosition( m_player->position() +
                          glm::vec3{ 0.0F, -10.0F, 12.0F } );
    m_player->attachChild( m_camera );
    m_level.add( m_camera );
    m_level.setActiveCamera( m_camera );
  }

  auto Game::initializeTerrain() -> void
  {
    constexpr int tileCount = 100;
    constexpr float tileSize = 2.0F;

    // Temporary solid-color textures; the ground mesh is still an asset slot.
    const auto grass = std::make_shared< const engine::Texture >(
        1U, 1U, std::vector< std::uint8_t >{ 75, 96, 51, 255 } );
    const auto asphalt = std::make_shared< const engine::Texture >(
        1U, 1U, std::vector< std::uint8_t >{ 65, 65, 65, 255 } );
    const auto roadMask = std::make_shared< const engine::Texture >(
        1U, 1U, std::vector< std::uint8_t >{ 255, 255, 255, 255 } );

    auto material = std::make_shared< engine::Material >();
    engine::MaterialLayer grassLayer;
    grassLayer.m_colorTexture = grass;
    engine::MaterialLayer asphaltLayer;
    asphaltLayer.m_colorTexture = asphalt;
    asphaltLayer.m_blendWeight = 0.0F;
    material->m_layers = { grassLayer, asphaltLayer };
    m_groundModel.m_meshes = { { .m_mesh = {}, .m_material = material } };

    for ( int y = 0; y < tileCount; ++y )
    {
      for ( int x = 0; x < tileCount; ++x )
      {
        auto& tile = addModel(
            m_groundModel,
            { ( static_cast< float >( x ) + 0.5F ) * tileSize,
              ( static_cast< float >( y ) + 0.5F ) * tileSize, 0.0F },
            { tileSize, tileSize, 0.1F } );

        if ( y == 10 || y == 11 )
        {
          TerrainOverlayPainter::paint( tile, *material, 1U, roadMask );
        }
      }
    }
  }

  auto Game::initializeHouse() -> void
  {
    constexpr float quarterTurn = std::numbers::pi_v< float > / 2.0F;

    // Wall segments are authored along X, with a one-meter repeat interval.
    m_longWallModel = engine::ModelExtender::extend(
        m_wallSegmentModel, { 1.0F, 0.0F, 0.0F }, 8U );
    m_shortWallModel = engine::ModelExtender::extend(
        m_wallSegmentModel, { 1.0F, 0.0F, 0.0F }, 3U );

    auto& house = addModel( m_floorModel, { 30.0F, 32.0F, 0.0F },
                            { 8.0F, 8.0F, 0.2F } );

    auto& backWall = addModel< engine::ContourDestructible >( m_longWallModel, { 26.5F, 36.0F, 1.5F },
                               { 8.0F, 0.2F, 3.0F } );
    auto& leftWall = addModel< engine::ContourDestructible >( m_longWallModel, { 26.0F, 28.5F, 1.5F },
                               { 8.0F, 0.2F, 3.0F },
                               { 0.0F, 0.0F, quarterTurn } );
    auto& rightWall = addModel< engine::ContourDestructible >( m_longWallModel, { 34.0F, 28.5F, 1.5F },
                                { 8.0F, 0.2F, 3.0F },
                                { 0.0F, 0.0F, quarterTurn } );
    auto& frontLeft = addModel< engine::ContourDestructible >( m_shortWallModel, { 26.5F, 28.0F, 1.5F },
                                { 3.0F, 0.2F, 3.0F } );
    auto& frontRight = addModel< engine::ContourDestructible >( m_shortWallModel, { 31.5F, 28.0F, 1.5F },
                                 { 3.0F, 0.2F, 3.0F } );
    house.attachChild( backWall );
    house.attachChild( leftWall );
    house.attachChild( rightWall );
    house.attachChild( frontLeft );
    house.attachChild( frontRight );

    auto& roof = addModel( m_roofModel, { 30.0F, 32.0F, 3.2F },
                           { 8.4F, 8.4F, 0.4F } );
    house.attachChild( roof );

    auto& sofa = addModel< engine::ComponentDestructible >(
        m_sofaModel, { 28.0F, 34.0F, 0.0F }, { 2.2F, 0.9F, 1.0F } );
    house.attachChild( sofa );

    auto& table = addModel( m_tableModel, { 30.0F, 33.0F, 0.0F },
                            { 1.4F, 0.8F, 0.75F } );
    auto& cabinet = addModel< engine::ComponentDestructible >( m_cabinetModel, { 33.0F, 35.0F, 0.0F },
                              { 1.2F, 0.5F, 2.0F } );
    auto& bed = addModel( m_bedModel, { 32.5F, 30.5F, 0.0F },
                          { 1.6F, 2.0F, 0.6F } );
    house.attachChild( table );
    house.attachChild( cabinet );
    house.attachChild( bed );

    auto& vase = addModel< engine::ShatterDestructible >(
        m_vaseModel, { 30.0F, 33.0F, 0.75F }, { 0.2F, 0.2F, 0.35F } );
    house.attachChild( vase );
  }

  auto Game::addTree( glm::vec3 position ) -> void
  {
    auto& tree = addModel< engine::CompoundDestructible >(
        m_treeModel, position, { 3.0F, 3.0F, 6.0F } );
    auto& stump = addModel( m_stumpModel, position,
                            { 0.6F, 0.6F, 0.5F } );
    auto& trunk = addModel( m_trunkModel,
                            position + glm::vec3{ 0.0F, 0.0F, 0.5F },
                            { 3.0F, 3.0F, 5.5F } );
    trunk.setMass( 150.0F );
    tree.addPart( stump );
    tree.addPart( trunk );
  }

  auto Game::update( double deltaTime, engine::EventQueue& eventQueue ) -> void
  {
    engine::Event event{};
    while ( eventQueue.pop( event ) )
    {
      const bool pressed = event.m_action == engine::KeyAction::Pressed;
      if ( event.m_key == engine::Key::Escape && pressed )
      {
        m_engine->terminate();
      }
      else if ( event.m_key == engine::Key::ReleaseAll )
      {
        m_movement = glm::vec3{ 0.0F };
      }
      else if ( event.m_key == engine::Key::B && pressed )
      {
        m_inventoryVisible = !m_inventoryVisible;
      }
      else if ( event.m_key == engine::Key::Left )
      {
        m_movement.x = pressed ? -1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Right )
      {
        m_movement.x = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Up )
      {
        m_movement.y = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Down )
      {
        m_movement.y = pressed ? -1.0F : 0.0F;
      }
    }

    constexpr float walkSpeed = 4.0F;
    const auto length = glm::length( m_movement );
    if ( m_player != nullptr )
    {
      // The engine will integrate velocity and resolve collisions.
      m_player->setVelocity( length > 0.0F
          ? m_movement / length * walkSpeed : glm::vec3{ 0.0F } );
    }

    // A destruction action needs an engine hit query before calling destroy().
    m_level.update( deltaTime );
  }

  auto Game::draw( engine::Renderer& renderer ) -> void
  {
    m_level.draw( renderer );
    drawHud( renderer );
  }

  auto Game::drawHud( engine::Renderer& renderer ) const -> void
  {
    constexpr glm::vec4 panel{ 0.04F, 0.04F, 0.04F, 0.85F };
    constexpr glm::vec4 white{ 1.0F };

    renderer.pushRectangle( { 0.0F, 0.90F }, { 1.0F, 0.10F }, panel );
    renderer.pushText( "Health", { 0.02F, 0.91F }, 0.025F, white );
    renderer.pushRectangle( { 0.02F, 0.95F }, { 0.25F, 0.02F },
                            { 0.2F, 0.2F, 0.2F, 1.0F } );
    renderer.pushRectangle( { 0.02F, 0.95F }, { 0.25F * m_health, 0.02F },
                            { 0.65F, 0.05F, 0.05F, 1.0F } );
    renderer.pushText( "B: Backpack", { 0.78F, 0.94F }, 0.025F, white );

    if ( m_inventoryVisible )
    {
      renderer.pushRectangle( { 0.65F, 0.15F }, { 0.32F, 0.60F }, panel );
      renderer.pushText( "Backpack", { 0.67F, 0.17F }, 0.035F, white );
      // Placeholder icon until the inventory assets are available.
      renderer.pushSprite( m_inventoryIcon, { 0.67F, 0.23F },
                           { 0.06F, 0.08F }, white );
    }
  }

  auto Game::terminate() -> void
  {
    m_camera.detachFromParent();
    m_player = nullptr;
    m_entities.clear();
    m_movement = glm::vec3{ 0.0F };
    m_inventoryVisible = false;
    m_health = 1.0F;
    m_engine = nullptr;
  }
}  // namespace game
