#include "scenery.h"

#include <array>
#include <cmath>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bat.h"
#include "breakable.h"
#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/model_shape.h"
#include "engine/game/particle_emitter.h"
#include "level_builder.h"
#include "level_definition.h"
#include "raven.h"
#include "trees.h"
#include "trigger_context.h"

namespace chaingore
{
  using namespace engine::game;
  namespace
  {
    constexpr glm::vec3 up{ 0, 1, 0 };

    // A lantern or light follows the lifetime of its support.
    template < class Base >
    class Supported final : public Base
    {
    public:
      template < class... Args >
      Supported( EntityId support, Args&&... args )
          : Base{ std::forward< Args >( args )... }, m_support{ support }
      {
      }

    protected:
      auto update( double, const Level& level, const EntityState&,
                   UpdateState& newState ) -> void override
      {
        const auto& parent = level.state( m_support ).m_appearance;
        newState.setVisible( parent.m_visible );
        newState.setOpacity( parent.m_opacity );
      }

    private:
      EntityId m_support;
    };

    auto stand( const engine::game::Model& model, glm::vec3 base, float yaw )
        -> TransformState
    {
      return { .m_position = base + .5F * model.naturalDimensions().y * up,
               .m_rotation = glm::angleAxis( yaw, up ) };
    }

    constexpr glm::vec3 farmhouse{ 141.8F, 0, 151 };
    constexpr int tiles = 15;
    constexpr float tileSize = 20.F;
    constexpr float extent = tiles * tileSize;

    constexpr auto road( int index ) -> bool
    {
      return index == 3 || index == 7 || index == 11;
    }
  }  // namespace

  auto LevelBuilder::box( std::string_view surface, glm::vec3 size,
                          float repeat ) -> Model
  {
    auto& model =
        boxes[ { std::string{ surface }, size.x, size.y, size.z, repeat } ];
    if ( !model )
      model =
          assets.createModel( "district-" + std::to_string( player ) + "-" +
                                  std::to_string( boxes.size() ),
                              engine::game::ModelShape::Box, size,
                              assets.loadMaterial( surface ), size / repeat );
    return model;
  }

  auto LevelBuilder::addProp( Model model, EntityState state, Kind kind,
                              EntityId fade, bool destructible, int health )
      -> EntityId
  {
    setAllCollisionShapesAttribute( state.m_geometry,
                                    CollisionShapeAttribute::Walkable, false );
    if ( !fade && state.m_physics.m_mass == 0.F )
      state.m_updatePolicy = UpdatePolicy::Never;
    std::unique_ptr< ModelEntity > body;
    if ( destructible )
      body = std::make_unique< Breakable >( std::move( model ),
                                            std::move( state ), kind, contexts,
                                            feedback, fade, health );
    else if ( fade )
      body = std::make_unique< Supported< ModelEntity > >(
          fade, std::move( model ), std::move( state ) );
    else
      body = std::make_unique< ModelEntity >( std::move( model ),
                                              std::move( state ) );
    const auto id = body->id();
    level.add( std::move( body ) );
    return id;
  }

  auto LevelBuilder::prop( std::string_view name, glm::vec3 base, float yaw,
                           Kind kind, std::string_view surface, EntityId fade,
                           bool destructible ) -> EntityId
  {
    const auto model = assets.loadModel( name );
    auto state = ModelEntity::initialState( *model );
    state.m_transform = stand( *model, base, yaw );
    state.m_appearance.m_castsShadow =
        kind != Kind::Glass && kind != Kind::Foliage;
    if ( !surface.empty() )
      state.m_appearance.m_materialOverride = assets.loadMaterial( surface );
    if ( kind == Kind::Foliage )
      setAllCollisionShapesAttribute( state.m_geometry,
                                      CollisionShapeAttribute::Solid, false );
    return addProp( model, std::move( state ), kind, fade, destructible );
  }

  auto LevelBuilder::detail( std::string_view name, glm::vec3 base, float yaw,
                             EntityId support ) -> void
  {
    const auto model = assets.loadModel( name );
    EntityState state;
    state.m_transform = stand( *model, base, yaw );
    state.m_geometry.m_dimensions = model->naturalDimensions();
    state.m_appearance.m_castsShadow = true;
    level.add( std::make_unique< Supported< ModelEntity > >(
        support, model, std::move( state ) ) );
  }

  auto LevelBuilder::light( glm::vec3 source, glm::vec3 color, float intensity,
                            float radius, EntityId support ) -> void
  {
    const LightSettings settings{ .m_color = color,
                                  .m_intensity = intensity,
                                  .m_radius = radius,
                                  .m_considersLightBlocking = false };
    const TransformState transform{ .m_position = source };
    if ( support )
      level.add( std::make_unique< Supported< Light > >( support, settings,
                                                         transform ) );
    else
      level.add( std::make_unique< Light >( settings, transform,
                                            UpdatePolicy::Never ) );
  }

  auto LevelBuilder::between( float low, float high ) -> float
  {
    if ( !random )
      throw std::logic_error( "Missing district seed" );
    return std::uniform_real_distribution< float >{ low, high }( *random );
  }

  auto LevelBuilder::verge( glm::vec3 base ) -> void
  {
    prop( "tufts", base, between( -1.3F, 1.3F ), Kind::Foliage );
    if ( between( 0, 1 ) < .64F )
      prop( "weeds", base + glm::vec3{ .41F, 0, .26F }, between( -.5F, .5F ),
            Kind::Foliage );
  }

  auto LevelBuilder::plant( std::string_view name, glm::vec3 base, float yaw,
                            std::string_view bark ) -> void
  {
    // Keep the existing placement even for trees with asymmetric crowns.
    const auto model = assets.loadModel( name );
    const auto pose = stand( *model, base, yaw );
    const auto root = pose.m_position - pose.m_rotation * model->localCenter();
    trees.plant( level, model, root, yaw, assets.loadMaterial( bark ) );
  }

  auto LevelBuilder::pine( glm::vec3 base, float yaw ) -> void
  {
    plant( "black-pine", base, yaw, "pine" );
    prop( "thicket", base, yaw, Kind::Foliage );
  }

  auto LevelBuilder::tree( glm::vec3 base ) -> void
  {
    const float variety = between( 0, 1 );
    const float yaw = between( -2 * quarterTurn, 2 * quarterTurn );
    if ( variety < .22F )
      return pine( base, yaw );
    const auto species = variety < .49F   ? "elder"
                         : variety < .79F ? "sapling"
                                          : "ash";
    plant( species, base, variety < .79F ? yaw : between( -3, 3 ),
           variety < .49F   ? "elder-bark"
           : variety < .79F ? "sapling-bark"
                            : "rail" );
    prop( "thicket", base, between( -1, 1 ), Kind::Foliage );
  }

  auto LevelBuilder::roadside( glm::vec3 centre, bool vertical,
                               bool shortVerge ) -> void
  {
    // At the approach to a junction keep the next house clear.
    for ( const float side : { -1.F, 1.F } )
      for ( int n = 0; n < 8; ++n )
      {
        const float along = between( -9.8F, shortVerge ? 3.8F : 9.8F );
        const float across = between( 3.43F, 8.46F ) * side;
        const auto point =
            centre + ( vertical ? glm::vec3{ across, 0, along }
                                : glm::vec3{ along, 0, across } );
        if ( n % 3 == 0 && std::abs( across ) > 5.5F )
          tree( point );
        verge( point );
      }
  }

  auto LevelBuilder::stone( glm::vec3 base, float yaw ) -> void
  {
    const auto model = assets.loadModel( "outcrop" );
    auto state = ModelEntity::initialState( *model );
    state.m_updatePolicy = UpdatePolicy::Never;
    state.m_transform = stand( *model, base, yaw );
    state.m_appearance.m_castsShadow = true;
    setAllCollisionShapesAttribute( state.m_geometry,
                                    CollisionShapeAttribute::Walkable, false );
    level.add( std::make_unique< ModelEntity >( model, std::move( state ) ) );
  }

  auto LevelBuilder::forest( glm::vec3 centre, int density ) -> void
  {
    for ( int n = 0; n < density; ++n )
    {
      const auto base = centre + glm::vec3{ between( -9.45F, 9.45F ), 0,
                                            between( -9.45F, 9.45F ) };
      if ( n % 4 )
        tree( base );
      else
        stone( base, between( -2, 2 ) );
      verge( base + glm::vec3{ .64F, 0, .4F } );
    }
  }

  auto LevelBuilder::terrain( const TerrainDefinition& terrain,
                              glm::vec3 centre, float yaw ) -> EntityId
  {
    constexpr float thickness = .08F;
    const auto side = terrain.m_tileSize;
    const auto width =
        static_cast< float >( terrain.m_rows.at( 0 ).size() ) * side;
    const auto depth = static_cast< float >( terrain.m_rows.size() ) * side;
    const auto rotation = glm::angleAxis( yaw, up );
    // One uninterrupted collision plane. Tiles only vary the appearance.
    EntityState land;
    land.m_updatePolicy = UpdatePolicy::Never;
    land.m_appearance.m_decalSurface = DecalSurface::CollisionMesh;
    land.m_transform = { .m_position = centre - .5F * thickness * up,
                         .m_rotation = rotation };
    land.m_geometry.m_dimensions = { width, thickness, depth };
    land.m_geometry.m_collisionMesh.push_back(
        { .m_dimensions = land.m_geometry.m_dimensions } );
    auto plane = std::make_unique< Entity >( std::move( land ) );
    const auto id = plane->id();
    level.add( std::move( plane ) );

    float z = .5F * ( side - depth );
    for ( const auto& row : terrain.m_rows )
    {
      float x = .5F * ( side - width );
      for ( const auto& name : row )
      {
        const auto& tile = terrain.m_tiles.at( name );
        const auto model =
            box( tile.m_material, { side, thickness, side }, 2.5F );
        auto state = ModelEntity::initialState( *model );
        const auto base = centre + rotation * glm::vec3{ x, -thickness, z };
        state.m_transform = stand( *model, base, yaw + tile.m_yaw );
        state.m_updatePolicy = UpdatePolicy::Never;
        level.add(
            std::make_unique< ModelEntity >( model, std::move( state ) ) );
        x += side;
      }
      z += side;
    }
    return id;
  }

  auto LevelBuilder::farmSurroundings() -> void
  {
    for ( int row = 0; row < tiles; ++row )
      for ( int col = 0; col < tiles; ++col )
      {
        const glm::vec3 centre =
            tileSize * glm::vec3{ static_cast< float >( col ) + .5F, 0,
                                  static_cast< float >( row ) + .5F };
        const bool northSouth = road( col );
        const bool eastWest = road( row );
        const bool junction = northSouth && eastWest;
        const bool woods = !northSouth && !eastWest;
        if ( woods )
          forest( centre, ( col + 2 * row ) % 5 ? 17 : 6 );
        else if ( !junction )
          roadside( centre, northSouth,
                    road( 1 + ( northSouth ? row : col ) ) );
      }
    constexpr int rails = 100;
    constexpr float stride = extent / rails;
    for ( const float edge : { 1.F, extent - 1.F } )
      for ( int n = 0; n < rails; ++n )
      {
        const float p = ( static_cast< float >( n ) + .5F ) * stride;
        prop( "split-rail.uv-1m", { p, 0, edge }, 0, Kind::Planks );
        prop( "split-rail.uv-1m", { edge, 0, p }, quarterTurn, Kind::Planks );
      }
  }

  auto LevelBuilder::fence( glm::vec3 start, int sections, float yaw ) -> void
  {
    const auto step = glm::angleAxis( yaw, up ) * glm::vec3{ 3, 0, 0 };
    for ( int i = 0; i < sections; ++i )
    {
      const auto base = start + step * static_cast< float >( i );
      prop( "split-rail.uv-1m", base, yaw + between( -.04F, .04F ),
            Kind::Planks );
      verge( base + glm::vec3{ .04F, 0, .36F } );
    }
  }

  auto LevelBuilder::serviceLamp( glm::vec3 base, float yaw, glm::vec3 color )
      -> void
  {
    const glm::vec3 forward{ std::sin( yaw ), 0, std::cos( yaw ) };
    const auto offset = assets.loadModel( "work-light" )->localCenter().z;
    const auto fixture =
        prop( "work-light", base + offset * forward, yaw, Kind::Metal );
    light( base + 2.07F * up + .84F * forward, color, 2.9F, 5.7F, fixture );
  }

  Fire::Fire( AssetManagerInterface& assets, glm::vec3 source, EntityId support,
              bool chimney )
      : m_source{ source },
        m_support{ support },
        m_smoke{ { .m_texture = assets.loadTexture( "smoke" ),
                   .m_launch = { -.14F, 1.18F, .09F },
                   .m_spread = { .18F, .26F, .13F },
                   .m_acceleration = { -.23F, -.12F, .15F },
                   .m_startSize = { .44F, .50F },
                   .m_endSize = { 1.82F, 2.12F },
                   .m_startColor = { .38F, .34F, .31F, .31F },
                   .m_endColor = { .63F, .65F, .68F, 0 },
                   .m_lifetime = 3.4F,
                   .m_spin = 1.2F,
                   .m_rate = 9.F,
                   .m_inheritVisibility = true } }
  {
    if ( !chimney )
      m_flame.emplace(
          ParticleEmitter::Settings{ .m_texture = assets.loadTexture( "flame" ),
                                     .m_launch = { 0, 1.3F, 0 },
                                     .m_spread = { .175F, 0, 0 },
                                     .m_startSize = { .65F, .99F },
                                     .m_endSize = { .2F, .3F },
                                     .m_startColor = { 1, .84F, .55F, .83F },
                                     .m_endColor = { 1, .84F, .55F, 0 },
                                     .m_lifetime = .47F,
                                     .m_angleSpread = .225F,
                                     .m_spin = .21F,
                                     .m_rate = 1.F / .046F,
                                     .m_inheritVisibility = true,
                                     .m_positionSpread = { .235F, 0, .2F } } );
  }

  auto Fire::update( Level& level, glm::vec3 observer, double dt ) -> void
  {
    if ( glm::distance( m_source, observer ) >= 42.F )
      return;
    TransformState source{ .m_position = m_source };
    if ( m_flame )
    {
      m_flame->update( level, source, dt, m_support );
      source.m_position.y += .86F;
    }
    m_smoke.update( level, source, dt, m_support );
  }

  auto LevelBuilder::animal( const AnimalDefinition& definition,
                             glm::vec3 position, float yaw ) -> EntityId
  {
    const auto model = assets.loadModel( definition.m_model );
    std::unique_ptr< ModelEntity > creature;
    if ( definition.m_type == AnimalDefinition::Type::Bat )
      creature = std::make_unique< Bat >( model, position, yaw );
    else
      creature =
          std::make_unique< Raven >( model, position, yaw, player, feedback );
    const auto id = creature->id();
    level.add( std::move( creature ) );
    return id;
  }

  auto LevelBuilder::fire( const FireDefinition& definition, glm::vec3 base,
                           float yaw ) -> EntityId
  {
    const bool campfire = definition.m_type == FireDefinition::Type::Campfire;
    const auto source = base + ( campfire ? .31F : 1.035F ) * up;
    const auto support = prop( definition.m_model, base, yaw,
                               campfire ? Kind::Planks : Kind::Metal );
    if ( !campfire )
      detail( "ember-bed", base + .924F * up, yaw, support );
    light( source + .4F * up, { 1, .32F, .085F }, 2.35F, 4.75F, support );
    fires.emplace_back( assets, source, support, false );
    return support;
  }

  auto LevelBuilder::farmyard( bool legacy ) -> void
  {
    if ( legacy )
    {
      house( Building::Farm, farmhouse, quarterTurn, true );
      house( Building::Barn, { 153.8F, 0, 140.8F }, 0, true );
      fire( { .m_type = FireDefinition::Type::Barrel, .m_model = "drum" },
            { 147.36F, 0, 154.47F }, 0 );
      fire( { .m_type = FireDefinition::Type::Campfire, .m_model = "campfire" },
            { 151.7F, 0, 153.43F }, 0 );
    }
    serviceLamp( { 155.7F, 0, 149.54F }, -1.08F, { .28F, .54F, .68F } );
    serviceLamp( { 150.06F, 0, 145.14F }, .33F, { .42F, .62F, .51F } );

    pine( { 141.26F, 0, 144.15F }, -.74F );
    pine( { 143.78F, 0, 141.1F }, .59F );
    pine( { 137.12F, 0, 148.64F }, 1.7F );
    pine( { 136.78F, 0, 153.18F }, -.24F );
    pine( { 147.83F, 0, 138.76F }, -1.2F );
    pine( { 159.98F, 0, 142.6F }, 1.F );
    constexpr std::array< glm::vec3, 4 > patches = {
        { { 144.9F, 0, 146.35F },
          { 148.8F, 0, 144.51F },
          { 154.87F, 0, 148.94F },
          { 145.74F, 0, 155.36F } } };
    for ( const auto base : patches )
    {
      verge( base );
      verge( base + glm::vec3{ .57F, 0, -.49F } );
      prop( "thicket", base, .76F, Kind::Foliage );
    }

    prop( "wind-pump", { 146.08F, 0, 158.67F }, .95F, Kind::Metal );
    prop( "pickup", { 156.85F, 0, 147.92F }, 1.06F, Kind::Metal );
    prop( "lockbox", { 146.51F, 0, 155.58F }, .51F, Kind::Metal );
    prop( "woodpile", { 145.97F, 0, 147.58F }, quarterTurn, Kind::Planks );
    prop( "packing-case.uv-1m", { 146.19F, 0, 153.57F }, .39F, Kind::Planks,
          "weathered-oak" );
    prop( "packing-case.uv-1m", { 150.19F, 0, 145.76F }, .2F, Kind::Planks,
          "weathered-oak" );
    prop( "drum", { 150.93F, 0, 145.41F }, -.57F, Kind::Metal );
    fence( { 154.6F, 0, 153.73F }, 2, -.08F );
    fence( { 153.19F, 0, 155.32F }, 2, -quarterTurn );
    fence( { 146.04F, 0, 144.06F }, 2, quarterTurn );

    tree( { 145.12F, 0, 144.69F } );
    constexpr glm::vec3 roost{ 159.45F, 0, 153.16F };
    plant( "sapling", roost, .71F, "sapling-bark" );
    stone( { 154.23F, 0, 154.57F }, .64F );
    for ( const float shift : { -4.F, -2.14F, 2.1F, 3.54F } )
    {
      verge( { 146.39F, 0, 151 + shift } );
      verge( { 153.8F + shift, 0, 145.33F } );
    }
    for ( const float shift : { -3.63F, -2.18F, 2.2F, 3.51F } )
      prop( "thicket", { 153.8F + shift, 0, 145.07F }, .24F, Kind::Foliage );

    if ( !legacy )
      return;
    for ( const float n : { 0.F, 1.F, 2.F, 3.F } )
      animal( { .m_type = AnimalDefinition::Type::Bat, .m_model = "bat" },
              roost + ( 2.4F + .38F * n ) * up, quarterTurn * n );
    for ( const float n : { -2.F, -1.F, 0.F, 1.F, 2.F } )
    {
      const auto perch = farmhouse + glm::vec3{ 0, 4.645F, 1.28F * n };
      animal( { .m_type = AnimalDefinition::Type::Raven, .m_model = "raven" },
              perch, 1.6F - .18F * n );
    }
  }

  auto LevelBuilder::hamlet( glm::vec3 centre, bool legacy ) -> void
  {
    const auto at = [ centre ]( float x, float z ) -> glm::vec3
    {
      return centre + glm::vec3{ x, 0, z };
    };
    const bool garage =
        centre.x == 150 || ( centre.x == 230 && centre.z == 150 );
    const bool lumberyard = centre.x < centre.z;
    if ( legacy )
    {
      house( garage ? Building::Station : Building::Cabin,
             at( garage ? -8.45F : -7.35F, 1 ), quarterTurn, true );
      house( lumberyard ? Building::Barn : Building::Farm, at( 3.73F, -9 ), 0,
             true );
    }

    if ( garage )
    {
      serviceLamp( at( -3.76F, -2.72F ), .68F, { 1, .095F, .045F } );
      prop( "pickup", at( 7.18F, -1.69F ), .18F, Kind::Metal );
      for ( const float shift : { -1.F, 0.F, 1.F } )
        prop( "drum", at( 5.48F + shift, 3.4F ), shift, Kind::Metal );
      prop( "packing-case.uv-1m", at( -4.93F, -4.32F ), .33F, Kind::Planks,
            "rail" );
    }
    else
    {
      prop( "wind-pump", at( -6.75F, 6.45F ), .55F, Kind::Metal );
      fence( at( 4.89F, 3.4F ), 2, 0 );
    }
    if ( lumberyard )
    {
      for ( const float x : { 4.4F, 6.1F, 7.8F } )
        prop( "woodpile", at( x, 5.1F ), 0, Kind::Planks );
      prop( "workbench.uv-1m", at( 5.2F, 7.41F ), -.24F, Kind::Planks, "rail" );
    }
    else if ( centre.x == centre.z )
    {
      prop( "truck", at( 6.69F, 6.86F ), .48F, Kind::Metal );
      plant( "snag", at( 9.15F, 5.67F ), .71F, "rail" );
    }
    else
    {
      fence( at( 3.44F, 5.33F ), 2, -quarterTurn );
      tree( at( 6.5F, 6.4F ) );
    }
    if ( legacy )
      fire( { .m_type = FireDefinition::Type::Barrel, .m_model = "drum" },
            at( -3.38F, 4.14F ), 0 );
    tree( at( -5.26F, -5.61F ) );
    for ( int n = 0; n < 8; ++n )
      verge( centre +
             glm::vec3{ between( 3.5F, 8.75F ), 0, between( 3.5F, 8.75F ) } );
  }

  auto LevelBuilder::farmDistrict( bool legacy ) -> void
  {
    farmSurroundings();
    farmyard( legacy );
    for ( const float x : { 70.F, 150.F, 230.F } )
      for ( const float z : { 70.F, 150.F, 230.F } )
        if ( x != 150 || z != 150 )
          hamlet( { x, 0, z }, legacy );
  }
}  // namespace chaingore
