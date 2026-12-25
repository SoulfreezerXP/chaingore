#include "chaingore/chaingore.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/camera.h"
#include "engine/game/collidable.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/entity.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/group_entity.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/material.h"
#include "engine/game/model_shape.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game/texture.h"
#include "engine/game/trigger.h"
#include "engine/game/world.h"
#include "chaingore/player.h"

namespace chaingore
{
  namespace
  {
    constexpr glm::vec3 firstHouseCenter{ 169.0F, 0.0F, 160.0F };
    constexpr glm::vec3 originalLightOffset{ 0.0F, 2.5F, 0.0F };
    constexpr glm::vec3 roomLightOffset{ 0.0F, 2.5F, 3.0F };

    // A stationary roof is one world object with three privately owned models.
    class Roof final : public engine::game::Entity, public engine::game::Collidable
    {
    public:
      Roof( glm::vec3 houseCenter, std::shared_ptr< const engine::game::Model > front,
            std::shared_ptr< const engine::game::Model > back,
            std::shared_ptr< const engine::game::Model > chimney )
          : m_front{ std::move( front ) }, m_back{ std::move( back ) },
            m_chimney{ std::move( chimney ) }
      {
        // Conservative bounds enclosing the two sloped panels and chimney.
        setPosition( houseCenter + glm::vec3{ 0.0F, 4.35F, 0.0F } );
        setDimensions( { 12.7F, 3.5F, 12.6F } );
        setUpdatePolicy( engine::game::UpdatePolicy::Never );

        m_front.setPosition( houseCenter + glm::vec3{ 0.0F, 3.95F, -3.1F } );
        m_front.setRotation( { -0.37F, 0.0F, 0.0F } );
        m_back.setPosition( houseCenter + glm::vec3{ 0.0F, 3.95F, 3.1F } );
        m_back.setRotation( { 0.37F, 0.0F, 0.0F } );
        m_chimney.setPosition( houseCenter + glm::vec3{ 3.0F, 4.81F, 2.0F } );

        // The level sees one collider, containing the original three shapes.
        for ( const auto* part : std::array{ &m_front, &m_back, &m_chimney } )
          m_collisionShapes.push_back( engine::game::CollisionShape{
              .m_position = part->position() - position(),
              .m_dimensions = part->dimensions(),
              .m_rotation = part->rotation() } );
      }

      [[nodiscard]] auto collisionShapes() const
          -> const std::vector< engine::game::CollisionShape >& override
      {
        return m_collisionShapes;
      }

      auto update( double ) -> void override {}

      auto draw( engine::game::RenderSubmissionInterface& renderer ) const -> void override
      {
        m_front.draw( renderer );
        m_back.draw( renderer );
        m_chimney.draw( renderer );
      }

    private:
      engine::game::ModelEntity m_front;
      engine::game::ModelEntity m_back;
      engine::game::ModelEntity m_chimney;
      std::vector< engine::game::CollisionShape > m_collisionShapes;
    };

    // Exercise inherited transforms independently of the composed roof.
    class RotatingHouse final : public engine::game::GroupEntity
    {
    public:
      auto update( double deltaTime ) -> void override
      {
        auto angles = rotation();
        constexpr float angularSpeed{ 0.05F };
        angles.y = std::remainder( angles.y + angularSpeed * static_cast< float >( deltaTime ),
                                   2.0F * std::numbers::pi_v< float > );
        setRotation( angles );
      }
    };

    class HouseFloor : public engine::game::CollidableModelEntity
    {
    public:
      HouseFloor( std::shared_ptr< const engine::game::Model > model,
                  engine::game::Entity& roof, const Player& player )
          : CollidableModelEntity{ std::move( model ) }, m_roof{ roof }, m_player{ player }
      {
      }

      auto onTrigger( const std::vector< engine::game::Trigger >& triggers ) -> void override
      {
        for ( const auto& trigger : triggers )
        {
          if ( trigger.m_source != &m_player )
            continue;

          if ( trigger.m_type == engine::game::TriggerType::Enter )
            m_roof.setVisible( false );
          else if ( trigger.m_type == engine::game::TriggerType::Exit )
            m_roof.setVisible( true );
        }
      }

    private:
      engine::game::Entity& m_roof;
      const Player& m_player;
    };
  }  // namespace

  auto ChainGore::initialize( engine::game::EngineToolsInterface& tools ) -> void
  {
    auto& assets = tools.assets();

    // Level
    engine::game::Level level;

    // Camera
    auto camera = std::make_unique< engine::game::Camera >();
    camera->setProjection( engine::game::Projection::Orthographic );

    // Player: position is the centre; the feet start at ground level.
    auto player =
        std::make_unique< Player >( assets.loadModel( "player_ext" ) );
    player->setPosition( { 160.0F, player->dimensions().y * 0.5F, 160.0F } );
    player->setWalkSpeed( 8.0F );
    player->setWalkAcceleration( 20.0F );
    player->setMass( 80.0F );
    player->setUpdatePolicy( engine::game::UpdatePolicy::Always );

    // Camera tracking
    camera->follow( *player, { 20.0F, 20.0F, 20.0F } );

    m_player = player.get();
    level.add( std::move( player ) );

    m_camera = camera.get();
    level.add( std::move( camera ) );

    // Terrain
    constexpr int tileCount{ 10 };
    constexpr glm::vec3 tileDimensions{ 32.0F, 0.1F, 32.0F };
    const auto terrainMaterial = assets.loadMaterial( "terrain" );
    const auto tileModel = assets.createModel(
        "terrain_tile", engine::game::ModelShape::Box, tileDimensions, terrainMaterial );

    // One unpainted variant and four reusable painted materials.
    // Share all surface textures; only the blend masks differ.
    std::mt19937 random{ std::random_device{}() };
    std::array< std::shared_ptr< const engine::game::Material >, 5 > variants{};

    for ( std::size_t i = 1; i < variants.size(); ++i )
    {
      const auto suffix = std::to_string( i );
      auto material = terrainMaterial->data();
      auto& soil = material.m_layers.at( 1 );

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

      soil.m_blendMaskTexture = assets.createTexture(
          "terrain_soil_mask_" + suffix,
          engine::game::Texture::Data{ .m_width = size, .m_height = size,
                                       .m_pixels = std::move( pixels ) } );
      soil.m_blendWeight = 1.0F;
      variants[ i ] = assets.createMaterial( "terrain_variant_" + suffix,
                                             std::move( material ) );
    }

    std::uniform_int_distribution< std::size_t > chooseVariant{
        0, variants.size() - 1 };

    for ( int z = 0; z < tileCount; ++z )
    {
      for ( int x = 0; x < tileCount; ++x )
      {
        auto tile = std::make_unique< engine::game::CollidableModelEntity >( tileModel );
        tile->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = tile->dimensions() } } );
        tile->setPosition( { ( static_cast< float >( x ) + 0.5F ) * tileDimensions.x,
                             -tileDimensions.y * 0.5F,
                             ( static_cast< float >( z ) + 0.5F ) * tileDimensions.z } );
        tile->setMaterialOverride( variants[ chooseVariant( random ) ] );

        level.add( std::move( tile ) );
      }
    }

    // House
    const auto wallMaterial = assets.loadMaterial( "wall" );
    const auto floorMaterial = assets.loadMaterial( "floor" );
    const auto frontRoofMaterial = assets.loadMaterial( "roof_front" );
    const auto backRoofMaterial = assets.loadMaterial( "roof_back" );
    const auto chimneyMaterial = assets.loadMaterial( "chimney" );

    constexpr float wallHeight{ 2.8F };
    constexpr float wallThickness{ 0.34F };
    constexpr float halfHouseWidth{ 6.0F };
    constexpr float innerEdge{ halfHouseWidth - wallThickness * 0.5F };
    constexpr float outerWidth{ 2.0F * halfHouseWidth + wallThickness };
    constexpr float innerWidth{ 2.0F * innerEdge };
    constexpr float entranceHalfWidth{ 1.5F };
    constexpr float entranceWallWidth{ innerEdge - entranceHalfWidth };
    constexpr float entranceWallCenter{ ( innerEdge + entranceHalfWidth ) * 0.5F };
    constexpr float leftPartitionWidth{ innerEdge - 2.0F };
    constexpr float rightPartitionWidth{ innerEdge + wallThickness * 0.5F };
    constexpr float frontPartitionWidth{ 2.0F - wallThickness * 0.5F };
    constexpr float backPartitionWidth{ innerEdge - 4.0F };
    constexpr float quarterTurn{ 1.57079632679F };

    // Share models and materials between the two houses.
    const auto frontRoofModel = assets.createModel(
        "house_roof_front", engine::game::ModelShape::Box,
        { 12.7F, 0.20F, 6.65F }, frontRoofMaterial );
    const auto backRoofModel = assets.createModel(
        "house_roof_back", engine::game::ModelShape::Box,
        { 12.7F, 0.20F, 6.65F }, backRoofMaterial );
    const auto chimneyModel = assets.createModel(
        "house_chimney", engine::game::ModelShape::Box,
        { 0.88F, 2.5F, 0.90F }, chimneyMaterial );

    const auto createWallMaterial =
        [ &assets, &wallMaterial ]( std::string_view id, float width )
        -> std::shared_ptr< const engine::game::Material >
    {
      auto data = wallMaterial->data();
      data.m_layers.at( 0 ).m_surfaceUvScale = { width, wallHeight };
      return assets.createMaterial( id, std::move( data ) );
    };

    const auto floorModel = assets.createModel(
        "house_floor", engine::game::ModelShape::Box,
        { 12.0F, 0.03F, 12.0F }, floorMaterial );

    const auto westWallMaterial =
        createWallMaterial( "house_wall_west_material", outerWidth );
    const auto westWallModel = assets.createModel(
        "house_wall_west", engine::game::ModelShape::Box,
        { outerWidth, wallHeight, wallThickness }, westWallMaterial );

    const auto eastWallMaterial =
        createWallMaterial( "house_wall_east_material", outerWidth );
    const auto eastWallModel = assets.createModel(
        "house_wall_east", engine::game::ModelShape::Box,
        { outerWidth, wallHeight, wallThickness }, eastWallMaterial );

    const auto southWallMaterial =
        createWallMaterial( "house_wall_south_material", innerWidth );
    const auto southWallModel = assets.createModel(
        "house_wall_south", engine::game::ModelShape::Box,
        { innerWidth, wallHeight, wallThickness }, southWallMaterial );

    const auto northLeftWallMaterial =
        createWallMaterial( "house_wall_north_left_material", entranceWallWidth );
    const auto northLeftWallModel = assets.createModel(
        "house_wall_north_left", engine::game::ModelShape::Box,
        { entranceWallWidth, wallHeight, wallThickness }, northLeftWallMaterial );

    const auto northRightWallMaterial =
        createWallMaterial( "house_wall_north_right_material", entranceWallWidth );
    const auto northRightWallModel = assets.createModel(
        "house_wall_north_right", engine::game::ModelShape::Box,
        { entranceWallWidth, wallHeight, wallThickness }, northRightWallMaterial );

    const auto leftPartitionMaterial =
        createWallMaterial( "house_partition_left_material", leftPartitionWidth );
    const auto leftPartitionModel = assets.createModel(
        "house_partition_left", engine::game::ModelShape::Box,
        { leftPartitionWidth, wallHeight, wallThickness }, leftPartitionMaterial );

    const auto rightPartitionMaterial =
        createWallMaterial( "house_partition_right_material", rightPartitionWidth );
    const auto rightPartitionModel = assets.createModel(
        "house_partition_right", engine::game::ModelShape::Box,
        { rightPartitionWidth, wallHeight, wallThickness }, rightPartitionMaterial );

    const auto frontPartitionMaterial =
        createWallMaterial( "house_partition_front_material", frontPartitionWidth );
    const auto frontPartitionModel = assets.createModel(
        "house_partition_front", engine::game::ModelShape::Box,
        { frontPartitionWidth, wallHeight, wallThickness }, frontPartitionMaterial );

    const auto backPartitionMaterial =
        createWallMaterial( "house_partition_back_material", backPartitionWidth );
    const auto backPartitionModel = assets.createModel(
        "house_partition_back", engine::game::ModelShape::Box,
        { backPartitionWidth, wallHeight, wallThickness }, backPartitionMaterial );

    // Ambient light
    auto ambientLight = std::make_unique< engine::game::Light >();
    ambientLight->setType( engine::game::LightType::Ambient );
    ambientLight->setIntensity( 1.0F );
    level.add( std::move( ambientLight ) );

    // Register independent entities, optionally linking them to the test hierarchy.
    const auto addPart = [ &level ]( std::unique_ptr< engine::game::Entity > part,
                                    engine::game::Entity* parent ) -> void
    {
      auto& child = *part;
      level.add( std::move( part ) );
      if ( parent )
        parent->attachChild( child );
    };

    for ( const bool attached : std::array{ false, true } )
    {
      const auto houseCenter = attached ? glm::vec3{ 185.0F, 0.0F, 160.0F }
                                        : firstHouseCenter;
      engine::game::Entity* house = nullptr;
      engine::game::Entity* roof = nullptr;

      if ( attached )
      {
        auto root = std::make_unique< RotatingHouse >();
        root->setPosition( houseCenter );
        house = root.get();
        level.add( std::move( root ) );

        auto roofGroup = std::make_unique< engine::game::GroupEntity >();
        roofGroup->setPosition( houseCenter );
        roof = roofGroup.get();
        addPart( std::move( roofGroup ), house );

        const auto addRoofPart = [ & ]( const std::shared_ptr< const engine::game::Model >& model,
                                        glm::vec3 offset, glm::vec3 rotation ) -> void
        {
          auto part = std::make_unique< engine::game::CollidableModelEntity >( model );
          part->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = part->dimensions() } } );
          part->setPosition( houseCenter + offset );
          part->setRotation( rotation );
          addPart( std::move( part ), roof );
        };
        addRoofPart( frontRoofModel, { 0.0F, 3.95F, -3.1F }, { -0.37F, 0.0F, 0.0F } );
        addRoofPart( backRoofModel, { 0.0F, 3.95F, 3.1F }, { 0.37F, 0.0F, 0.0F } );
        addRoofPart( chimneyModel, { 3.0F, 4.81F, 2.0F }, glm::vec3{ 0.0F } );
      }
      else
      {
        auto roofEntity = std::make_unique< Roof >(
            houseCenter, frontRoofModel, backRoofModel, chimneyModel );
        roof = roofEntity.get();
        level.add( std::move( roofEntity ) );
      }

      // Floor
      auto floor = std::make_unique< HouseFloor >( floorModel, *roof, *m_player );
      // Solid floor plus a non-blocking volume spanning the interior above it.
      floor->setCollisionShapes( {
          engine::game::CollisionShape{ .m_dimensions = floor->dimensions() },
          engine::game::CollisionShape{
              .m_position = { 0.0F, ( floor->dimensions().y + wallHeight ) * 0.5F, 0.0F },
              .m_dimensions = { floor->dimensions().x - wallThickness, wallHeight,
                                floor->dimensions().z - wallThickness },
              .m_blocking = false } } );
      floor->setPosition( houseCenter + glm::vec3{ 0.0F, 0.015F, 0.0F } );
      floor->setRotation( glm::vec3{ 0.0F } );

      addPart( std::move( floor ), house );

      // Side walls span the full outside width; cross walls fit between them.
      // A three-metre entrance faces the camera on the +Z side.
      auto westWall = std::make_unique< engine::game::CollidableModelEntity >( westWallModel );
      westWall->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = westWall->dimensions() } } );
      westWall->setPosition( houseCenter + glm::vec3{ -6.0F, 1.4F, 0.0F } );
      westWall->setRotation( { 0.0F, quarterTurn, 0.0F } );

      addPart( std::move( westWall ), house );

      auto eastWall = std::make_unique< engine::game::CollidableModelEntity >( eastWallModel );
      eastWall->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = eastWall->dimensions() } } );
      eastWall->setPosition( houseCenter + glm::vec3{ 6.0F, 1.4F, 0.0F } );
      eastWall->setRotation( { 0.0F, quarterTurn, 0.0F } );

      addPart( std::move( eastWall ), house );

      auto southWall = std::make_unique< engine::game::CollidableModelEntity >( southWallModel );
      southWall->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = southWall->dimensions() } } );
      southWall->setPosition( houseCenter + glm::vec3{ 0.0F, 1.4F, -6.0F } );
      southWall->setRotation( { 0.0F, 0.0F, 0.0F } );

      addPart( std::move( southWall ), house );

      auto northLeftWall = std::make_unique< engine::game::CollidableModelEntity >( northLeftWallModel );
      northLeftWall->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = northLeftWall->dimensions() } } );
      northLeftWall->setPosition( houseCenter + glm::vec3{ -entranceWallCenter, 1.4F, 6.0F } );
      northLeftWall->setRotation( { 0.0F, 0.0F, 0.0F } );

      addPart( std::move( northLeftWall ), house );

      auto northRightWall = std::make_unique< engine::game::CollidableModelEntity >( northRightWallModel );
      northRightWall->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = northRightWall->dimensions() } } );
      northRightWall->setPosition( houseCenter + glm::vec3{ entranceWallCenter, 1.4F, 6.0F } );
      northRightWall->setRotation( { 0.0F, 0.0F, 0.0F } );

      addPart( std::move( northRightWall ), house );

      // Interior partitions with door openings.
      auto leftPartition = std::make_unique< engine::game::CollidableModelEntity >( leftPartitionModel );
      leftPartition->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = leftPartition->dimensions() } } );
      leftPartition->setPosition( houseCenter + glm::vec3{ -innerEdge + leftPartitionWidth * 0.5F, 1.4F, 0.0F } );
      leftPartition->setRotation( { 0.0F, 0.0F, 0.0F } );

      addPart( std::move( leftPartition ), house );

      auto rightPartition = std::make_unique< engine::game::CollidableModelEntity >( rightPartitionModel );
      rightPartition->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = rightPartition->dimensions() } } );
      rightPartition->setPosition( houseCenter + glm::vec3{ innerEdge - rightPartitionWidth * 0.5F, 1.4F, 0.0F } );
      rightPartition->setRotation( { 0.0F, 0.0F, 0.0F } );

      addPart( std::move( rightPartition ), house );

      auto frontPartition = std::make_unique< engine::game::CollidableModelEntity >( frontPartitionModel );
      frontPartition->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = frontPartition->dimensions() } } );
      frontPartition->setPosition( houseCenter + glm::vec3{ 0.0F, 1.4F, -( wallThickness * 0.5F + frontPartitionWidth * 0.5F ) } );
      frontPartition->setRotation( { 0.0F, quarterTurn, 0.0F } );

      addPart( std::move( frontPartition ), house );

      auto backPartition = std::make_unique< engine::game::CollidableModelEntity >( backPartitionModel );
      backPartition->setCollisionShapes( { engine::game::CollisionShape{ .m_dimensions = backPartition->dimensions() } } );
      backPartition->setPosition( houseCenter + glm::vec3{ 0.0F, 1.4F, -( innerEdge - backPartitionWidth * 0.5F ) } );
      backPartition->setRotation( { 0.0F, quarterTurn, 0.0F } );

      addPart( std::move( backPartition ), house );

      // Point light inside the house
      auto light = std::make_unique< engine::game::Light >();
      light->setType( engine::game::LightType::Point );
      // Keep the source out of solid wall geometry. The original position
      // remains reproducible in the stationary house via the G key.
      light->setPosition( houseCenter + roomLightOffset );
      light->setColor( { 1.0F, 1.0F, 1.0F } );
      light->setRadius( 10.0F );
      light->setDimensions( { 0.12F, 0.12F, 0.12F } );

      m_houseLights[ attached ? 1U : 0U ] = light.get();
      addPart( std::move( light ), house );

      // Furniture: independent coarse collision boxes from the earlier scene.
      // Both the visual model and the collision box stand on the floor.
      auto bed = std::make_unique< engine::game::CollidableModelEntity >(
          assets.loadModel( "bed" ) );
      bed->setPosition( houseCenter + glm::vec3{ -4.0F, 0.03F + bed->dimensions().y * 0.5F, 3.0F } );

      bed->setCollisionShapes( { engine::game::CollisionShape{
          .m_position = { 0.0F, ( 1.385F - bed->dimensions().y ) * 0.5F, 0.0F },
          .m_dimensions = { 2.40F, 1.385F, 1.33F } } } );

      addPart( std::move( bed ), house );

      auto cabinet = std::make_unique< engine::game::CollidableModelEntity >(
          assets.loadModel( "cabinet" ) );
      cabinet->setPosition( houseCenter + glm::vec3{ 4.0F, 0.03F + cabinet->dimensions().y * 0.5F, 4.0F } );

      cabinet->setCollisionShapes( { engine::game::CollisionShape{
          .m_position = { 0.0F, ( 2.015F - cabinet->dimensions().y ) * 0.5F, 0.0F },
          .m_dimensions = { 0.99F, 2.015F, 0.884F } } } );

      addPart( std::move( cabinet ), house );

      auto couch = std::make_unique< engine::game::CollidableModelEntity >(
          assets.loadModel( "couch" ) );
      couch->setPosition( houseCenter + glm::vec3{ 4.0F, 0.03F + couch->dimensions().y * 0.5F, -3.0F } );

      couch->setCollisionShapes( { engine::game::CollisionShape{
          .m_position = { 0.0F, ( 1.24F - couch->dimensions().y ) * 0.5F, 0.0F },
          .m_dimensions = { 2.22F, 1.24F, 1.00F } } } );

      addPart( std::move( couch ), house );

      auto table = std::make_unique< engine::game::CollidableModelEntity >(
          assets.loadModel( "table" ) );
      table->setPosition( houseCenter + glm::vec3{ -4.0F, 0.03F + table->dimensions().y * 0.5F, -3.0F } );

      table->setCollisionShapes( { engine::game::CollisionShape{
          .m_position = { 0.0F, ( 0.785F - table->dimensions().y ) * 0.5F, 0.0F },
          .m_dimensions = { 1.04F, 0.785F, 0.74F } } } );

      addPart( std::move( table ), house );

      auto stool = std::make_unique< engine::game::CollidableModelEntity >(
          assets.loadModel( "stool" ) );
      stool->setPosition( houseCenter + glm::vec3{ -3.0F, 0.03F + stool->dimensions().y * 0.5F, -2.5F } );

      stool->setCollisionShapes( { engine::game::CollisionShape{
          .m_position = { 0.0F, ( 0.70F - stool->dimensions().y ) * 0.5F, 0.0F },
          .m_dimensions = { 0.80F, 0.70F, 0.70F } } } );

      addPart( std::move( stool ), house );
    }

    // Trees: centre positions with the bottom at ground level.
    const auto treeModel = assets.loadModel( "tree" );
    auto tree1 = std::make_unique< engine::game::CollidableModelEntity >( treeModel );

    // Only the trunk blocks movement, starting at ground level.
    const std::vector< engine::game::CollisionShape > treeShapes{
        engine::game::CollisionShape{
            .m_position = { 0.0F, ( 2.60F - tree1->dimensions().y ) * 0.5F, 0.0F },
            .m_dimensions = { 0.52F, 2.60F, 0.52F } } };

    tree1->setPosition( { 159.0F, tree1->dimensions().y * 0.5F, 149.0F } );

    tree1->setCollisionShapes( treeShapes );

    level.add( std::move( tree1 ) );

    auto tree2 = std::make_unique< engine::game::CollidableModelEntity >( treeModel );
    tree2->setPosition( { 157.0F, tree2->dimensions().y * 0.5F, 171.0F } );

    tree2->setCollisionShapes( treeShapes );

    level.add( std::move( tree2 ) );

    auto tree3 = std::make_unique< engine::game::CollidableModelEntity >( treeModel );
    tree3->setPosition( { 168.0F, tree3->dimensions().y * 0.5F, 175.0F } );

    tree3->setCollisionShapes( treeShapes );

    level.add( std::move( tree3 ) );

    auto tree4 = std::make_unique< engine::game::CollidableModelEntity >( treeModel );
    tree4->setPosition( { 180.0F, tree4->dimensions().y * 0.5F, 168.0F } );

    tree4->setCollisionShapes( treeShapes );

    level.add( std::move( tree4 ) );

    auto tree5 = std::make_unique< engine::game::CollidableModelEntity >( treeModel );
    tree5->setPosition( { 179.0F, tree5->dimensions().y * 0.5F, 149.0F } );

    tree5->setCollisionShapes( treeShapes );

    level.add( std::move( tree5 ) );

    auto tree6 = std::make_unique< engine::game::CollidableModelEntity >( treeModel );
    tree6->setPosition( { 149.0F, tree6->dimensions().y * 0.5F, 160.0F } );

    tree6->setCollisionShapes( treeShapes );

    level.add( std::move( tree6 ) );

    // World
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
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
      // Temporary reference-level diagnostics. Release avoids key-repeat toggles.
      else if ( event.m_key == engine::game::Key::V && !pressed )
      {
        for ( auto* light : m_houseLights )
          if ( light )
            light->setConsidersLightBlocking( !light->considersLightBlocking() );
      }
      else if ( event.m_key == engine::game::Key::G && !pressed && m_houseLights.front() )
      {
        auto& light = *m_houseLights.front();
        light.setPosition( light.position() == firstHouseCenter + roomLightOffset
                               ? firstHouseCenter + originalLightOffset
                               : firstHouseCenter + roomLightOffset );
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

    const auto viewport = tools.viewportDimensions();
    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    m_world.update( deltaTime, m_camera, aspectRatio );
  }

  auto ChainGore::draw( const engine::game::EngineToolsInterface& tools, engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    const auto viewport = tools.viewportDimensions();
    const auto aspectRatio = viewport.y > 0.0F ? viewport.x / viewport.y : 0.0F;
    m_world.draw( renderer, m_camera, aspectRatio );
  }

  auto ChainGore::terminate() -> void
  {
    // Player
    m_player = nullptr;
    m_camera = nullptr;
    m_houseLights.fill( nullptr );
    m_playerMovement = glm::vec2{ 0.0F };
  }
}  // namespace chaingore
