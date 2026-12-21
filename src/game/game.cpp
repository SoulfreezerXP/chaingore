#include "game/game.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera.h"
#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/level.h"
#include "engine/material.h"
#include "engine/model_creator.h"
#include "engine/model_entity.h"
#include "engine/renderer.h"
#include "engine/texture.h"
#include "engine/world.h"
#include "game/player.h"

namespace game
{
  namespace
  {
    // Experimental soil patches. Keep the mask borders at zero so any
    // two variants meet on grass.
    auto createTerrainMask( std::string id, std::mt19937& random )
        -> std::shared_ptr< const engine::Texture >
    {
      constexpr std::uint32_t size{ 512 };
      std::uniform_real_distribution< float > center{ 0.23F, 0.77F };
      std::uniform_real_distribution< float > radius{ 0.10F, 0.21F };
      std::array< glm::vec3, 5 > patches{};
      for ( auto& patch : patches )
        patch = { center( random ), center( random ), radius( random ) };

      std::vector< std::uint8_t > pixels(
          static_cast< std::size_t >( size ) * size * 4U, 255U );
      for ( std::uint32_t y = 0; y < size; ++y )
      {
        for ( std::uint32_t x = 0; x < size; ++x )
        {
          const auto u = ( static_cast< float >( x ) + 0.5F ) / size;
          const auto v = ( static_cast< float >( y ) + 0.5F ) / size;
          float blend{};
          for ( const auto& patch : patches )
          {
            const auto dx = u - patch.x;
            const auto dy = v - patch.y;
            const auto distance = std::sqrt( dx * dx + dy * dy );
            const auto weight = std::clamp(
                ( patch.z - distance ) / ( patch.z * 0.25F ), 0.0F, 1.0F );
            blend = std::max( blend, weight * weight * ( 3.0F - 2.0F * weight ) );
          }

          const auto value = static_cast< std::uint8_t >( blend * 255.0F );
          const auto offset =
              ( static_cast< std::size_t >( y ) * size + x ) * 4U;
          pixels[ offset ] = value;
          pixels[ offset + 1U ] = value;
          pixels[ offset + 2U ] = value;
        }
      }
      return std::make_shared< const engine::Texture >(
          std::move( id ), size, size, std::move( pixels ) );
    }

    auto addHousePiece(
        engine::Engine& engine, engine::Level& level, const std::string& id,
        glm::vec3 position, glm::vec3 size, glm::vec3 rotation,
        const std::shared_ptr< const engine::Material >& material ) -> void
    {
      const auto model = engine.createModel(
          id, engine::ModelShape::Box, size, material );
      auto entity = std::make_shared< engine::ModelEntity >( model );
      entity->setPosition( position );
      entity->setRotation( rotation );
      level.add( std::move( entity ) );
    }

    auto addHouseWall( engine::Engine& engine, engine::Level& level,
                       const engine::Material& wallMaterial,
                       const std::string& id, float length,
                       glm::vec3 position, float angle ) -> void
    {
      constexpr float wallHeight{ 2.8F };
      constexpr float wallThickness{ 0.34F };
      auto material = std::make_shared< engine::Material >(
          id + "_material", wallMaterial );
      material->m_layers.at( 0 ).m_surfaceUvScale = { length, wallHeight };
      addHousePiece( engine, level, id, position,
                     { length, wallHeight, wallThickness },
                     { 0.0F, angle, 0.0F }, material );
    }

    auto addHouse( engine::Engine& engine, engine::Level& level,
                   glm::vec3 center ) -> void
    {
      const auto wallMaterial = engine.loadMaterial( "wall" );
      const auto floorMaterial = engine.loadMaterial( "floor" );
      const auto frontRoofMaterial = engine.loadMaterial( "roof_front" );
      const auto backRoofMaterial = engine.loadMaterial( "roof_back" );
      const auto chimneyMaterial = engine.loadMaterial( "chimney" );

      addHousePiece( engine, level, "house_floor",
                     center + glm::vec3{ 0.0F, 0.015F, 0.0F },
                     { 12.0F, 0.03F, 12.0F }, glm::vec3{ 0.0F },
                     floorMaterial );

      constexpr float quarterTurn{ 1.57079632679F };
      // Exterior walls with a two-metre entrance on the south side.
      addHouseWall( engine, level, *wallMaterial, "house_wall_west", 12.0F,
                    center + glm::vec3{ -6.0F, 1.4F, 0.0F }, quarterTurn );
      addHouseWall( engine, level, *wallMaterial, "house_wall_east", 12.0F,
                    center + glm::vec3{ 6.0F, 1.4F, 0.0F }, quarterTurn );
      addHouseWall( engine, level, *wallMaterial, "house_wall_north", 12.0F,
                    center + glm::vec3{ 0.0F, 1.4F, 6.0F }, 0.0F );
      addHouseWall( engine, level, *wallMaterial, "house_wall_south_left", 5.0F,
                    center + glm::vec3{ -3.5F, 1.4F, -6.0F }, 0.0F );
      addHouseWall( engine, level, *wallMaterial, "house_wall_south_right", 5.0F,
                    center + glm::vec3{ 3.5F, 1.4F, -6.0F }, 0.0F );

      // Interior partitions with door openings.
      addHouseWall( engine, level, *wallMaterial, "house_partition_left", 4.0F,
                    center + glm::vec3{ -4.0F, 1.4F, 0.0F }, 0.0F );
      addHouseWall( engine, level, *wallMaterial, "house_partition_right", 6.0F,
                    center + glm::vec3{ 3.0F, 1.4F, 0.0F }, 0.0F );
      addHouseWall( engine, level, *wallMaterial, "house_partition_front", 2.0F,
                    center + glm::vec3{ 0.0F, 1.4F, 1.0F }, quarterTurn );
      addHouseWall( engine, level, *wallMaterial, "house_partition_back", 2.0F,
                    center + glm::vec3{ 0.0F, 1.4F, 5.0F }, quarterTurn );

      // Separate pitched roof panels; gable infills and roof visibility
      // are intentionally deferred.
      addHousePiece( engine, level, "house_roof_front",
                     center + glm::vec3{ 0.0F, 3.95F, -3.1F },
                     { 12.7F, 0.20F, 6.65F }, { -0.37F, 0.0F, 0.0F },
                     frontRoofMaterial );
      addHousePiece( engine, level, "house_roof_back",
                     center + glm::vec3{ 0.0F, 3.95F, 3.1F },
                     { 12.7F, 0.20F, 6.65F }, { 0.37F, 0.0F, 0.0F },
                     backRoofMaterial );

      // Independent chimney entity for a future smoke emitter.
      addHousePiece( engine, level, "house_chimney",
                     center + glm::vec3{ 3.0F, 4.81F, 2.0F },
                     { 0.88F, 2.5F, 0.90F }, glm::vec3{ 0.0F },
                     chimneyMaterial );
    }
  }  // namespace

  auto Game::initialize( engine::Engine& engine ) -> void
  {
    // Level
    auto level = std::make_unique< engine::Level >();

    // Camera
    auto camera = std::make_shared< engine::Camera >();
    camera->setProjection( engine::Projection::Orthographic );

    // Terrain
    constexpr int tileCount{ 10 };
    constexpr glm::vec3 tileDimensions{ 32.0F, 0.1F, 32.0F };
    const auto terrainMaterial = engine.loadMaterial( "terrain" );
    const auto tileModel = engine.createModel(
        "terrain_tile", engine::ModelShape::Box, tileDimensions, terrainMaterial );

    // One unpainted variant and four reusable painted materials.
    // Share all surface textures; only the blend masks differ.
    std::mt19937 random{ std::random_device{}() };
    std::array< std::shared_ptr< const engine::Material >, 5 > variants{};
    for ( std::size_t i = 1; i < variants.size(); ++i )
    {
      const auto suffix = std::to_string( i );
      auto material = std::make_shared< engine::Material >(
          "terrain_variant_" + suffix, *terrainMaterial );
      auto& soil = material->m_layers.at( 1 );
      soil.m_blendMaskTexture = createTerrainMask(
          "terrain_soil_mask_" + suffix, random );
      soil.m_blendWeight = 1.0F;
      variants[ i ] = std::move( material );
    }
    std::uniform_int_distribution< std::size_t > chooseVariant{
        0, variants.size() - 1 };

    for ( int z = 0; z < tileCount; ++z )
    {
      for ( int x = 0; x < tileCount; ++x )
      {
        auto tile = std::make_unique< engine::ModelEntity >( tileModel );
        tile->setPosition( { ( static_cast< float >( x ) + 0.5F ) * tileDimensions.x,
                             -tileDimensions.y * 0.5F,
                             ( static_cast< float >( z ) + 0.5F ) * tileDimensions.z } );
        tile->setMaterialOverride( variants[ chooseVariant( random ) ] );
        level->add( std::move( tile ) );
      }
    }

    // Player
    auto player =
        std::make_shared< Player >( engine.loadModel( "player_ext" ) );
    player->setPosition( { static_cast< float >( tileCount ) * tileDimensions.x * 0.5F,
                           0.0F,
                           static_cast< float >( tileCount ) * tileDimensions.z * 0.5F } );
    player->setWalkSpeed( 4.0F );
    player->setWalkAcceleration( 20.0F );
    player->setMass( 80.0F );
    // Camera tracking
    camera->follow( player, { 10.0F, 10.0F, 10.0F } );
    m_player = player;
    level->add( std::move( player ) );
    level->add( camera );
    level->setActiveCamera( camera );

    // House
    addHouse( engine, *level, { 169.0F, 0.0F, 160.0F } );

    // Furniture
    auto bed = std::make_shared< engine::ModelEntity >(
        engine.loadModel( "bed" ) );
    bed->setPosition( { 165.0F, 0.03F, 163.0F } );
    level->add( std::move( bed ) );

    auto cabinet = std::make_shared< engine::ModelEntity >(
        engine.loadModel( "cabinet" ) );
    cabinet->setPosition( { 173.0F, 0.03F, 164.0F } );
    level->add( std::move( cabinet ) );

    auto couch = std::make_shared< engine::ModelEntity >(
        engine.loadModel( "couch" ) );
    couch->setPosition( { 173.0F, 0.03F, 157.0F } );
    level->add( std::move( couch ) );

    auto table = std::make_shared< engine::ModelEntity >(
        engine.loadModel( "table" ) );
    table->setPosition( { 165.0F, 0.03F, 157.0F } );
    level->add( std::move( table ) );

    auto stool = std::make_shared< engine::ModelEntity >(
        engine.loadModel( "stool" ) );
    stool->setPosition( { 166.0F, 0.03F, 157.5F } );
    level->add( std::move( stool ) );

    // Trees
    const auto treeModel = engine.loadModel( "tree" );
    for ( const auto& position : std::array< glm::vec3, 6 >{
             glm::vec3{ 159.0F, 0.0F, 149.0F },
             glm::vec3{ 157.0F, 0.0F, 171.0F },
             glm::vec3{ 168.0F, 0.0F, 175.0F },
             glm::vec3{ 180.0F, 0.0F, 168.0F },
             glm::vec3{ 179.0F, 0.0F, 149.0F },
             glm::vec3{ 149.0F, 0.0F, 160.0F } } )
    {
      auto tree = std::make_shared< engine::ModelEntity >( treeModel );
      tree->setPosition( position );
      level->add( std::move( tree ) );
    }

    // World
    auto world = std::make_unique< engine::World >();
    world->add( std::move( level ) );
    world->activateLevel( 0 );

    // Engine
    engine.add( std::move( world ) );

    // Activation
    engine.activateWorld( 0 );
  }

  auto Game::update( engine::Engine& engine, double deltaTime,
                     engine::EventQueue& eventQueue ) -> void
  {
    engine::Event event{};

    while ( eventQueue.pop( event ) )
    {
      const bool pressed = event.m_action == engine::KeyAction::Pressed;

      if ( event.m_key == engine::Key::Escape && pressed )
      {
        engine.terminate();
        return;
      }
      else if ( event.m_key == engine::Key::ReleaseAll )
        m_playerMovement = glm::vec2{ 0.0F };
      else if ( event.m_key == engine::Key::Left )
        m_playerMovement.x = pressed ? -1.0F : 0.0F;
      else if ( event.m_key == engine::Key::Right )
        m_playerMovement.x = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::Key::Up )
        m_playerMovement.y = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::Key::Down )
        m_playerMovement.y = pressed ? -1.0F : 0.0F;
    }

    // Player
    if ( const auto player = m_player.lock() )
    {
      const auto camera = engine.activeWorld().activeLevel().activeCamera();
      if ( camera )
        player->setWalkDirection(
            camera->screenToGroundDirection( m_playerMovement ) );
    }

    auto& world = engine.activeWorld();
    const auto viewport = engine.viewportDimensions();
    if ( viewport.x > 0.0F && viewport.y > 0.0F )
      world.activeLevel().setAspectRatio( viewport.x / viewport.y );

    world.update( deltaTime );
  }

  auto Game::draw( engine::Engine& engine, engine::Renderer& renderer ) -> void
  {
    engine.activeWorld().draw( renderer );

    // TODO: Submit game-specific UI/overlays.
  }

  auto Game::terminate() -> void
  {
    // Player
    m_player.reset();
    m_playerMovement = glm::vec2{ 0.0F };
  }
}  // namespace game
