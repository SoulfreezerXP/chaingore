#include "chaingore/chaingore.h"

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

#include "engine/game/asset_manager.h"
#include "engine/game/camera.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/material.h"
#include "engine/game/model_shape.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game/texture.h"
#include "engine/game/world.h"
#include "chaingore/player.h"

namespace chaingore
{
  auto ChainGore::initialize( engine::game::EngineToolsInterface& tools ) -> void
  {
    // Level
    engine::game::Level level;

    // Camera
    auto camera = std::make_unique< engine::game::Camera >();
    camera->setProjection( engine::game::Projection::Orthographic );

    // Player: position is the centre; the feet start at ground level.
    auto player =
        std::make_unique< Player >( tools.assets().loadModel( "player_ext" ) );
    player->setPosition( { 160.0F, player->dimensions().y * 0.5F, 160.0F } );
    player->setWalkSpeed( 8.0F );
    player->setWalkAcceleration( 20.0F );
    player->setMass( 80.0F );

    // Camera tracking
    camera->follow( *player, { 20.0F, 20.0F, 20.0F } );

    m_player = player.get();
    level.add( std::move( player ) );

    m_camera = camera.get();
    level.add( std::move( camera ) );

    // Terrain
    constexpr int tileCount{ 10 };
    constexpr glm::vec3 tileDimensions{ 32.0F, 0.1F, 32.0F };
    const auto terrainMaterial = tools.assets().loadMaterial( "terrain" );
    const auto tileModel = tools.assets().createModel(
        "terrain_tile", engine::game::ModelShape::Box, tileDimensions, terrainMaterial );

    // One unpainted variant and four reusable painted materials.
    // Share all surface textures; only the blend masks differ.
    std::mt19937 random{ std::random_device{}() };
    std::array< std::shared_ptr< const engine::game::Material >, 5 > variants{};

    for ( std::size_t i = 1; i < variants.size(); ++i )
    {
      const auto suffix = std::to_string( i );
      auto material = std::make_shared< engine::game::Material >(
          "terrain_variant_" + suffix, *terrainMaterial );
      auto& soil = material->m_layers.at( 1 );

      // Generate this variant's soil blend mask.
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

      soil.m_blendMaskTexture = std::make_shared< const engine::game::Texture >(
          "terrain_soil_mask_" + suffix, size, size, std::move( pixels ) );
      soil.m_blendWeight = 1.0F;
      variants[ i ] = std::move( material );
    }

    std::uniform_int_distribution< std::size_t > chooseVariant{
        0, variants.size() - 1 };

    for ( int z = 0; z < tileCount; ++z )
    {
      for ( int x = 0; x < tileCount; ++x )
      {
        auto tile = std::make_unique< engine::game::ModelEntity >( tileModel );
        tile->setPosition( { ( static_cast< float >( x ) + 0.5F ) * tileDimensions.x,
                             -tileDimensions.y * 0.5F,
                             ( static_cast< float >( z ) + 0.5F ) * tileDimensions.z } );
        tile->setMaterialOverride( variants[ chooseVariant( random ) ] );

        level.add( std::move( tile ) );
      }
    }

    // House
    const glm::vec3 houseCenter{ 169.0F, 0.0F, 160.0F };
    const auto wallMaterial = tools.assets().loadMaterial( "wall" );
    const auto floorMaterial = tools.assets().loadMaterial( "floor" );
    const auto frontRoofMaterial = tools.assets().loadMaterial( "roof_front" );
    const auto backRoofMaterial = tools.assets().loadMaterial( "roof_back" );
    const auto chimneyMaterial = tools.assets().loadMaterial( "chimney" );

    constexpr float wallHeight{ 2.8F };
    constexpr float wallThickness{ 0.34F };
    constexpr float quarterTurn{ 1.57079632679F };

    // Floor
    const auto floorModel = tools.assets().createModel(
        "house_floor", engine::game::ModelShape::Box,
        { 12.0F, 0.03F, 12.0F }, floorMaterial );

    auto floor = std::make_unique< engine::game::ModelEntity >( floorModel );
    floor->setPosition( houseCenter + glm::vec3{ 0.0F, 0.015F, 0.0F } );
    floor->setRotation( glm::vec3{ 0.0F } );

    level.add( std::move( floor ) );

    // Exterior walls with a two-metre entrance on the south side.
    auto westWallMaterial = std::make_shared< engine::game::Material >(
        "house_wall_west_material", *wallMaterial );
    westWallMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 12.0F, wallHeight };
    const auto westWallModel = tools.assets().createModel(
        "house_wall_west", engine::game::ModelShape::Box,
        { 12.0F, wallHeight, wallThickness }, westWallMaterial );

    auto westWall = std::make_unique< engine::game::ModelEntity >( westWallModel );
    westWall->setPosition( houseCenter + glm::vec3{ -6.0F, 1.4F, 0.0F } );
    westWall->setRotation( { 0.0F, quarterTurn, 0.0F } );

    level.add( std::move( westWall ) );

    auto eastWallMaterial = std::make_shared< engine::game::Material >(
        "house_wall_east_material", *wallMaterial );
    eastWallMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 12.0F, wallHeight };
    const auto eastWallModel = tools.assets().createModel(
        "house_wall_east", engine::game::ModelShape::Box,
        { 12.0F, wallHeight, wallThickness }, eastWallMaterial );

    auto eastWall = std::make_unique< engine::game::ModelEntity >( eastWallModel );
    eastWall->setPosition( houseCenter + glm::vec3{ 6.0F, 1.4F, 0.0F } );
    eastWall->setRotation( { 0.0F, quarterTurn, 0.0F } );

    level.add( std::move( eastWall ) );

    auto northWallMaterial = std::make_shared< engine::game::Material >(
        "house_wall_north_material", *wallMaterial );
    northWallMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 12.0F, wallHeight };
    const auto northWallModel = tools.assets().createModel(
        "house_wall_north", engine::game::ModelShape::Box,
        { 12.0F, wallHeight, wallThickness }, northWallMaterial );

    auto northWall = std::make_unique< engine::game::ModelEntity >( northWallModel );
    northWall->setPosition( houseCenter + glm::vec3{ 0.0F, 1.4F, 6.0F } );
    northWall->setRotation( { 0.0F, 0.0F, 0.0F } );

    level.add( std::move( northWall ) );

    auto southLeftWallMaterial = std::make_shared< engine::game::Material >(
        "house_wall_south_left_material", *wallMaterial );
    southLeftWallMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 5.0F, wallHeight };
    const auto southLeftWallModel = tools.assets().createModel(
        "house_wall_south_left", engine::game::ModelShape::Box,
        { 5.0F, wallHeight, wallThickness }, southLeftWallMaterial );

    auto southLeftWall = std::make_unique< engine::game::ModelEntity >( southLeftWallModel );
    southLeftWall->setPosition( houseCenter + glm::vec3{ -3.5F, 1.4F, -6.0F } );
    southLeftWall->setRotation( { 0.0F, 0.0F, 0.0F } );

    level.add( std::move( southLeftWall ) );

    auto southRightWallMaterial = std::make_shared< engine::game::Material >(
        "house_wall_south_right_material", *wallMaterial );
    southRightWallMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 5.0F, wallHeight };
    const auto southRightWallModel = tools.assets().createModel(
        "house_wall_south_right", engine::game::ModelShape::Box,
        { 5.0F, wallHeight, wallThickness }, southRightWallMaterial );

    auto southRightWall = std::make_unique< engine::game::ModelEntity >( southRightWallModel );
    southRightWall->setPosition( houseCenter + glm::vec3{ 3.5F, 1.4F, -6.0F } );
    southRightWall->setRotation( { 0.0F, 0.0F, 0.0F } );

    level.add( std::move( southRightWall ) );

    // Interior partitions with door openings.
    auto leftPartitionMaterial = std::make_shared< engine::game::Material >(
        "house_partition_left_material", *wallMaterial );
    leftPartitionMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 4.0F, wallHeight };
    const auto leftPartitionModel = tools.assets().createModel(
        "house_partition_left", engine::game::ModelShape::Box,
        { 4.0F, wallHeight, wallThickness }, leftPartitionMaterial );

    auto leftPartition = std::make_unique< engine::game::ModelEntity >( leftPartitionModel );
    leftPartition->setPosition( houseCenter + glm::vec3{ -4.0F, 1.4F, 0.0F } );
    leftPartition->setRotation( { 0.0F, 0.0F, 0.0F } );

    level.add( std::move( leftPartition ) );

    auto rightPartitionMaterial = std::make_shared< engine::game::Material >(
        "house_partition_right_material", *wallMaterial );
    rightPartitionMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 6.0F, wallHeight };
    const auto rightPartitionModel = tools.assets().createModel(
        "house_partition_right", engine::game::ModelShape::Box,
        { 6.0F, wallHeight, wallThickness }, rightPartitionMaterial );

    auto rightPartition = std::make_unique< engine::game::ModelEntity >( rightPartitionModel );
    rightPartition->setPosition( houseCenter + glm::vec3{ 3.0F, 1.4F, 0.0F } );
    rightPartition->setRotation( { 0.0F, 0.0F, 0.0F } );

    level.add( std::move( rightPartition ) );

    auto frontPartitionMaterial = std::make_shared< engine::game::Material >(
        "house_partition_front_material", *wallMaterial );
    frontPartitionMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 2.0F, wallHeight };
    const auto frontPartitionModel = tools.assets().createModel(
        "house_partition_front", engine::game::ModelShape::Box,
        { 2.0F, wallHeight, wallThickness }, frontPartitionMaterial );

    auto frontPartition = std::make_unique< engine::game::ModelEntity >( frontPartitionModel );
    frontPartition->setPosition( houseCenter + glm::vec3{ 0.0F, 1.4F, 1.0F } );
    frontPartition->setRotation( { 0.0F, quarterTurn, 0.0F } );

    level.add( std::move( frontPartition ) );

    auto backPartitionMaterial = std::make_shared< engine::game::Material >(
        "house_partition_back_material", *wallMaterial );
    backPartitionMaterial->m_layers.at( 0 ).m_surfaceUvScale = { 2.0F, wallHeight };
    const auto backPartitionModel = tools.assets().createModel(
        "house_partition_back", engine::game::ModelShape::Box,
        { 2.0F, wallHeight, wallThickness }, backPartitionMaterial );

    auto backPartition = std::make_unique< engine::game::ModelEntity >( backPartitionModel );
    backPartition->setPosition( houseCenter + glm::vec3{ 0.0F, 1.4F, 5.0F } );
    backPartition->setRotation( { 0.0F, quarterTurn, 0.0F } );

    level.add( std::move( backPartition ) );

    // Roof panels; gable infills and roof visibility are deferred.
    const auto frontRoofModel = tools.assets().createModel(
        "house_roof_front", engine::game::ModelShape::Box,
        { 12.7F, 0.20F, 6.65F }, frontRoofMaterial );

    auto frontRoof = std::make_unique< engine::game::ModelEntity >( frontRoofModel );
    frontRoof->setPosition( houseCenter + glm::vec3{ 0.0F, 3.95F, -3.1F } );
    frontRoof->setRotation( { -0.37F, 0.0F, 0.0F } );

    level.add( std::move( frontRoof ) );

    const auto backRoofModel = tools.assets().createModel(
        "house_roof_back", engine::game::ModelShape::Box,
        { 12.7F, 0.20F, 6.65F }, backRoofMaterial );

    auto backRoof = std::make_unique< engine::game::ModelEntity >( backRoofModel );
    backRoof->setPosition( houseCenter + glm::vec3{ 0.0F, 3.95F, 3.1F } );
    backRoof->setRotation( { 0.37F, 0.0F, 0.0F } );

    level.add( std::move( backRoof ) );

    // Chimney
    const auto chimneyModel = tools.assets().createModel(
        "house_chimney", engine::game::ModelShape::Box,
        { 0.88F, 2.5F, 0.90F }, chimneyMaterial );

    auto chimney = std::make_unique< engine::game::ModelEntity >( chimneyModel );
    chimney->setPosition( houseCenter + glm::vec3{ 3.0F, 4.81F, 2.0F } );
    chimney->setRotation( glm::vec3{ 0.0F } );

    level.add( std::move( chimney ) );

    // Ambient light
    auto ambientLight = std::make_unique< engine::game::Light >();
    ambientLight->setType( engine::game::LightType::Ambient );
    ambientLight->setIntensity( 1.0F );
    level.add( std::move( ambientLight ) );

    // Point light inside the house
    auto light = std::make_unique< engine::game::Light >();
    light->setType( engine::game::LightType::Point );
    light->setPosition( { 169.0F, 2.5F, 160.0F } );
    light->setColor( { 1.0F, 1.0F, 1.0F } );
    light->setRadius( 10.0F );

    level.add( std::move( light ) );

    // Furniture: centre positions with the bottom on top of the floor.
    auto bed = std::make_unique< engine::game::ModelEntity >(
        tools.assets().loadModel( "bed" ) );
    bed->setPosition( { 165.0F, 0.03F + bed->dimensions().y * 0.5F, 163.0F } );

    level.add( std::move( bed ) );

    auto cabinet = std::make_unique< engine::game::ModelEntity >(
        tools.assets().loadModel( "cabinet" ) );
    cabinet->setPosition( { 173.0F, 0.03F + cabinet->dimensions().y * 0.5F, 164.0F } );

    level.add( std::move( cabinet ) );

    auto couch = std::make_unique< engine::game::ModelEntity >(
        tools.assets().loadModel( "couch" ) );
    couch->setPosition( { 173.0F, 0.03F + couch->dimensions().y * 0.5F, 157.0F } );

    level.add( std::move( couch ) );

    auto table = std::make_unique< engine::game::ModelEntity >(
        tools.assets().loadModel( "table" ) );
    table->setPosition( { 165.0F, 0.03F + table->dimensions().y * 0.5F, 157.0F } );

    level.add( std::move( table ) );

    auto stool = std::make_unique< engine::game::ModelEntity >(
        tools.assets().loadModel( "stool" ) );
    stool->setPosition( { 166.0F, 0.03F + stool->dimensions().y * 0.5F, 157.5F } );

    level.add( std::move( stool ) );

    // Trees: centre positions with the bottom at ground level.
    const auto treeModel = tools.assets().loadModel( "tree" );

    auto tree1 = std::make_unique< engine::game::ModelEntity >( treeModel );
    tree1->setPosition( { 159.0F, tree1->dimensions().y * 0.5F, 149.0F } );

    level.add( std::move( tree1 ) );

    auto tree2 = std::make_unique< engine::game::ModelEntity >( treeModel );
    tree2->setPosition( { 157.0F, tree2->dimensions().y * 0.5F, 171.0F } );

    level.add( std::move( tree2 ) );

    auto tree3 = std::make_unique< engine::game::ModelEntity >( treeModel );
    tree3->setPosition( { 168.0F, tree3->dimensions().y * 0.5F, 175.0F } );

    level.add( std::move( tree3 ) );

    auto tree4 = std::make_unique< engine::game::ModelEntity >( treeModel );
    tree4->setPosition( { 180.0F, tree4->dimensions().y * 0.5F, 168.0F } );

    level.add( std::move( tree4 ) );

    auto tree5 = std::make_unique< engine::game::ModelEntity >( treeModel );
    tree5->setPosition( { 179.0F, tree5->dimensions().y * 0.5F, 149.0F } );

    level.add( std::move( tree5 ) );

    auto tree6 = std::make_unique< engine::game::ModelEntity >( treeModel );
    tree6->setPosition( { 149.0F, tree6->dimensions().y * 0.5F, 160.0F } );

    level.add( std::move( tree6 ) );

    // World
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
  }

  auto ChainGore::saveOldStates() -> void
  {
    m_world.saveOldStates();
  }

  auto ChainGore::update( engine::game::EngineToolsInterface& tools, double deltaTime,
                     engine::game::EventReaderInterface& eventQueue ) -> void
  {
    engine::game::Event event{};

    while ( eventQueue.pop( event ) )
    {
      const bool pressed = event.m_action == engine::game::KeyAction::Pressed;

      if ( event.m_key == engine::game::Key::Escape && pressed )
      {
        tools.requestExit();

        return;
      }
      else if ( event.m_key == engine::game::Key::ReleaseAll )
        m_playerMovement = glm::vec2{ 0.0F };
      else if ( event.m_key == engine::game::Key::Left )
        m_playerMovement.x = pressed ? -1.0F : 0.0F;
      else if ( event.m_key == engine::game::Key::Right )
        m_playerMovement.x = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::game::Key::Up )
        m_playerMovement.y = pressed ? 1.0F : 0.0F;
      else if ( event.m_key == engine::game::Key::Down )
        m_playerMovement.y = pressed ? -1.0F : 0.0F;
    }

    // Player
    if ( m_player && m_camera )
      m_player->setWalkDirection(
          m_camera->screenToGroundDirection( m_playerMovement ) );

    m_world.update( deltaTime );
  }

  auto ChainGore::draw( const engine::game::EngineToolsInterface&, engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    m_world.draw( renderer );
  }

  auto ChainGore::terminate() -> void
  {
    // Player
    m_player = nullptr;
    m_camera = nullptr;
    m_playerMovement = glm::vec2{ 0.0F };
  }
}  // namespace chaingore
