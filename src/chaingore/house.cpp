#include <algorithm>
#include <cmath>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "breakable.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "level_builder.h"
#include "level_definition.h"
#include "player_camera.h"
#include "player_controls.h"
#include "roof.h"
#include "trigger_context.h"
#include "wall.h"

namespace chaingore
{
  namespace
  {
    using namespace engine::game;
    using Kind = Breakable::Kind;
    constexpr glm::vec3 up{ 0, 1, 0 };

    struct Plan
    {
      float width, depth, height, rise, entry, porch;
      std::string_view outside, inside, gable;
    };

    auto design( Building type ) -> Plan
    {
      if ( type == Building::Station )
        return { .width = 8,
                 .depth = 6,
                 .height = 2.9F,
                 .rise = 0,
                 .entry = 1.8F,
                 .porch = 3.7F,
                 .outside = "limewash",
                 .inside = "washroom",
                 .gable = {} };
      if ( type == Building::Barn )
        return { .width = 10,
                 .depth = 8,
                 .height = 3.65F,
                 .rise = 2.25F,
                 .entry = 3.2F,
                 .porch = .85F,
                 .outside = "byre",
                 .inside = "stable",
                 .gable = "gable-loft" };
      if ( type == Building::Cabin )
        return { .width = 6,
                 .depth = 5,
                 .height = 2.68F,
                 .rise = 1.32F,
                 .entry = 1.8F,
                 .porch = .85F,
                 .outside = "masonry",
                 .inside = "washroom",
                 .gable = "gable-shed" };
      return { .width = 8,
               .depth = 6,
               .height = 2.9F,
               .rise = 1.62F,
               .entry = 1.8F,
               .porch = 2,
               .outside = "farmhouse",
               .inside = "wallpaper",
               .gable = "gable-lodge" };
    }

    // A cut replaces the section's boxes. Keep the mounting point in wall
    // coordinates so a surviving strip elsewhere cannot support the fixture.
    class WallFixture final : public ModelEntity
    {
    public:
      WallFixture( std::shared_ptr< const Model > model, glm::vec2 anchor )
          : ModelEntity{ std::move( model ),
                         TransformState{},
                         {},
                         {},
                         AppearanceState{ .m_castsShadow = true } },
            m_anchor{ anchor }
      {
      }

    protected:
      auto update( double, const Level& level, const EntityState&,
                   UpdateState& next ) -> void override
      {
        const auto& wall = level.state( level.parentOf( id() ) );
        for ( const auto& part : wall.m_geometry.m_collisionMesh )
        {
          const auto offset = m_anchor - glm::vec2{ part.m_position };
          if ( std::abs( offset.x ) <= .5F * part.m_dimensions.x &&
               std::abs( offset.y ) <= .5F * part.m_dimensions.y )
            return;
        }
        next.setVisible( false );
        next.setUpdatePolicy( UpdatePolicy::Never );
      }

    private:
      glm::vec2 m_anchor;
    };

    // One opacity per facade, including its trim. Project the eye-to-chest
    // line onto the wall and test only the pieces still present after cuts.
    class Facade final : public Entity
    {
    public:
      Facade( EntityId player, const CameraInput& camera, glm::vec3 origin,
              float yaw, glm::vec3 size, bool nearSide, glm::vec3 wallSize )
          : Entity{ EntityState{
                .m_transform = { .m_position = origin,
                                 .m_rotation = glm::angleAxis( yaw, up ) },
                .m_geometry = { .m_dimensions = size.x > 0 ? size : wallSize,
                                .m_collisionMesh = {} } } },
            m_player{ player },
            m_camera{ camera },
            m_half{ size * .5F },
            m_near{ nearSide }
      {
      }
      auto include( EntityId id ) -> void
      {
        m_sections.push_back( id );
      }

    protected:
      auto update( double dt, const Level& level, const EntityState& oldState,
                   UpdateState& newState ) -> void override
      {
        const auto& player = level.state( m_player );
        const auto centre = player.m_transform.m_position;
        const auto inverse = glm::conjugate( oldState.m_transform.m_rotation );
        const auto relative =
            inverse * ( centre - oldState.m_transform.m_position );
        bool hide = false;
        const bool iso = m_camera.m_view == View::Isometric;
        if ( m_half.x == 0.F || ( std::abs( relative.x ) < m_half.x &&
                                  std::abs( relative.z ) < m_half.z &&
                                  relative.y < 2 * m_half.y ) )
        {
          if ( iso && m_half.x > 0.F )
            hide = m_near;
          else
          {
            const auto chest =
                centre + up * ( .28F * level.dimensions( m_player ).y );
            hide = obstructs( level, chest, cameraEye( m_camera, centre ) );
          }
        }
        const float step = iso ? 1.F : static_cast< float >( dt ) / .15F;
        newState.setOpacity( std::clamp(
            oldState.m_appearance.m_opacity + ( hide ? -step : step ), 0.F,
            1.F ) );
      }

    private:
      EntityId m_player;
      const CameraInput& m_camera;
      glm::vec3 m_half;
      bool m_near;
      std::vector< EntityId > m_sections;

      [[nodiscard]] auto obstructs( const Level& level, glm::vec3 chest,
                                    glm::vec3 eye ) const -> bool
      {
        for ( auto section : m_sections )
        {
          const auto& wall = level.state( section );
          const auto& transform = wall.m_transform;
          const auto inverse = glm::conjugate( transform.m_rotation );
          const auto from = inverse * ( chest - transform.m_position );
          const auto delta = inverse * ( eye - chest );
          if ( std::abs( delta.z ) < 1.e-5F )
            continue;
          for ( const auto& part : wall.m_geometry.m_collisionMesh )
          {
            const auto time = ( part.m_position.z - from.z ) / delta.z;
            if ( time < 0 || time > 1 )
              continue;
            const auto offset = from + time * delta - part.m_position;
            if ( std::abs( offset.x ) <= .5F * part.m_dimensions.x &&
                 std::abs( offset.y ) <= .5F * part.m_dimensions.y )
              return true;
          }
        }
        return false;
      }
    };

  }  // namespace

  // Wall pieces on either side of an opening retain one continuous UV region.
  auto LevelBuilder::facade( const WallDefinition& wall, glm::vec3 base,
                             float yaw, glm::vec3 centre, glm::vec3 room,
                             bool nearSide ) -> EntityId
  {
    const auto facing = glm::angleAxis( yaw, up );
    const auto point = [ & ]( float across, float elevation ) -> glm::vec3
    {
      return base + facing * glm::vec3{ across, elevation, 0 };
    };
    const auto width = wall.m_size.x, height = wall.m_size.y;
    auto face = std::make_unique< Facade >(
        player, camera, room.x > 0 ? centre : base + .5F * height * up, yaw,
        room, nearSide, wall.m_size );
    const auto fade = face->id();
    const auto span = [ & ]( float left, float right, float bottom,
                             float top ) -> void
    {
      if ( right - left < .001F || top - bottom < .001F )
        return;
      const float across = ( left + right ) * .5F,
                  elevation = ( bottom + top ) * .5F;
      auto section = std::make_unique< Wall >(
          assets,
          TransformState{ .m_position = point( across, elevation ),
                          .m_rotation = facing },
          glm::vec3{ right - left, top - bottom, wall.m_size.z },
          wall.m_outside, wall.m_inside, contexts, feedback, fade,
          glm::vec2{ width, height },
          glm::vec2{ across, elevation - height * .5F }, wall.m_destructible );
      face->include( section->id() );
      level.add( std::move( section ) );
    };
    float left = -.5F * width;
    for ( const auto& opening : wall.m_openings )
    {
      const bool window = opening.m_type == OpeningDefinition::Type::Window;
      float extent = opening.m_width, bottom = 0.F, top = opening.m_height;
      if ( window )
      {
        const auto glass =
            assets.loadModel( "glass-pane" )->naturalDimensions();
        const auto frame = assets.loadModel( "casement" )->naturalDimensions();
        extent = glass.x;
        bottom = opening.m_sill + .5F * ( frame.y - glass.y );
        top = bottom + glass.y;
      }
      const float begin = opening.m_at - .5F * extent,
                  end = opening.m_at + .5F * extent;
      if ( begin < left || end > .5F * width || bottom < 0.F || top > height )
        throw std::invalid_argument(
            "Overlapping or out-of-bounds wall opening at " +
            std::to_string( opening.m_at ) );
      span( left, begin, 0, height );
      span( begin, end, 0, bottom );
      span( begin, end, top, height );
      left = end;
      if ( window )
      {
        prop( "casement", point( opening.m_at, opening.m_sill ), yaw,
              Kind::Planks, {}, fade, wall.m_destructible );
        prop( "glass-pane", point( opening.m_at, bottom ), yaw, Kind::Glass, {},
              fade, wall.m_destructible );
      }
    }
    span( left, .5F * width, 0, height );
    level.add( std::move( face ) );
    return fade;
  }

  auto LevelBuilder::house( const HouseDefinition& home, glm::vec3 base,
                            float yaw ) -> EntityId
  {
    if ( home.m_variant )
      return house( *home.m_variant, base, yaw, false );
    const auto rotation = glm::angleAxis( yaw, up );
    const auto world = [ & ]( glm::vec3 point ) -> glm::vec3
    {
      return base + rotation * point;
    };
    const auto size = home.m_size;
    const auto width = size.x, height = size.y, depth = size.z;
    ground( { .m_surface = home.m_floor, .m_size = { width, .08F, depth } },
            { .m_position = base, .m_rotation = rotation } );
    facade( home.m_walls.at( 0 ), world( { 0, 0, .5F * depth } ), yaw );
    facade( home.m_walls.at( 1 ), world( { 0, 0, -.5F * depth } ),
            yaw + 2 * quarterTurn );
    facade( home.m_walls.at( 2 ), world( { -.5F * width, 0, 0 } ),
            yaw - quarterTurn );
    facade( home.m_walls.at( 3 ), world( { .5F * width, 0, 0 } ),
            yaw + quarterTurn );

    std::vector< Roof::Panel > panels;
    if ( home.m_rise == 0.F )
      panels.push_back(
          { .m_model = box( home.m_roof, { width + .6F, .2F, depth + .6F } ),
            .m_transform = { .m_position = world( { 0, height, 0 } ),
                             .m_rotation = rotation } } );
    else
    {
      const auto pitch = std::atan2( home.m_rise, .5F * depth );
      const auto run = std::hypot( home.m_rise, .5F * depth ) + .4F;
      const auto gable = assets.loadModel( "gable-lodge" );
      const auto dimensions = gable->naturalDimensions();
      for ( const auto sign : { -1.F, 1.F } )
      {
        const auto slope =
            rotation * glm::angleAxis( sign * pitch, glm::vec3{ 1, 0, 0 } );
        const auto ridge = world( { 0, height + home.m_rise, 0 } );
        panels.push_back(
            { .m_model = box( home.m_roof, { width + .8F, .16F, run } ),
              .m_transform = {
                  .m_position =
                      ridge + slope * glm::vec3{ 0, 0, sign * .5F * run },
                  .m_rotation = slope } } );
        panels.push_back(
            { .m_model = gable,
              .m_transform = { .m_position =
                                   world( { sign * .5F * width,
                                            height + .5F * home.m_rise, 0 } ),
                               .m_rotation = glm::angleAxis(
                                   yaw + sign * quarterTurn, up ),
                               .m_scale = { depth / dimensions.x,
                                            home.m_rise / dimensions.y, 1 } },
              .m_current = { .m_materialOverride = assets.loadMaterial(
                                 home.m_walls.at( 0 ).m_outside ) } } );
      }
    }
    auto roof =
        std::make_unique< Roof >( player, world( { 0, .5F * height, 0 } ), size,
                                  std::move( panels ), camera, yaw );
    const auto id = roof->id();
    level.add( std::move( roof ) );
    return id;
  }

  class LevelBuilder::House
  {
  public:
    House( LevelBuilder& district, Building kind, glm::vec3 foundation,
           float heading )
        : site{ district },
          type{ kind },
          plan{ design( kind ) },
          centre{ foundation },
          yaw{ heading }
    {
    }

    auto assemble( bool legacyFurniture ) -> EntityId
    {
      const auto front = shell();
      entrance( front );
      const auto smoke = roof();
      if ( legacyFurniture )
        furnishLegacyHouse();
      auto cover = std::make_unique< Roof >(
          site.player, centre + plan.height * .5F * up,
          glm::vec3{ plan.width, plan.height, plan.depth }, std::move( panels ),
          site.camera, yaw, plan.entry + .4F, plan.porch );
      if ( smoke )
        site.fires.emplace_back( site.assets, *smoke, cover->id(), true );
      const auto id = cover->id();
      site.level.add( std::move( cover ) );
      return id;
    }

  private:
    LevelBuilder& site;
    Building type;
    Plan plan;
    glm::vec3 centre;
    float yaw;
    glm::quat rotation{ glm::angleAxis( yaw, up ) };
    float x{ plan.width * .5F }, z{ plan.depth * .5F },
        side{ yaw == 0 ? 1.F : -1.F };
    std::vector< Roof::Panel > panels{};

    [[nodiscard]] auto world( glm::vec3 point ) const -> glm::vec3
    {
      return centre + rotation * point;
    }
    auto item( std::string_view model, glm::vec3 base, float turn = 0,
               Kind kind = Kind::Planks, std::string_view surface = {},
               EntityId fade = {} ) -> EntityId
    {
      return site.prop( model, world( base ), yaw + turn, kind, surface, fade );
    }
    auto floor( std::string_view material, glm::vec3 size, glm::vec3 pos )
        -> void
    {
      const auto model = site.box( material, size, 2.1F );
      auto state = ModelEntity::initialState( *model );
      state.m_appearance.m_decalSurface = DecalSurface::Box;
      state.m_transform = { .m_position = world( pos ),
                            .m_rotation = rotation };
      state.m_updatePolicy = UpdatePolicy::Never;
      site.level.add(
          std::make_unique< ModelEntity >( model, std::move( state ) ) );
    }
    auto post( std::string_view surface, glm::vec3 dimensions,
               glm::vec3 position, Kind kind, EntityId fade = {} ) -> void
    {
      const auto model = site.box( surface, dimensions );
      auto state = ModelEntity::initialState( *model );
      state.m_transform = { .m_position = world( position ),
                            .m_rotation = rotation };
      state.m_appearance.m_castsShadow = true;
      state.m_geometry.m_collisionMesh.push_back(
          { .m_dimensions = dimensions } );
      site.addProp( model, std::move( state ), kind, fade );
    }

    auto cover( std::string_view material, glm::vec3 size, glm::vec3 pos,
                float pitch = 0 ) -> void
    {
      panels.push_back(
          { .m_model = site.box( material, size ),
            .m_transform = {
                .m_position = world( pos ),
                .m_rotation =
                    rotation *
                    glm::angleAxis( pitch, glm::vec3{ 1, 0, 0 } ) } } );
    }

    auto wall( glm::vec3 base, float turn, float width, float windowSpacing,
               float sill, bool front = false ) -> EntityId
    {
      const bool sideWall = std::abs( turn ) == quarterTurn;
      const auto size = sideWall
                            ? glm::vec3{ plan.depth, plan.height, plan.width }
                            : glm::vec3{ plan.width, plan.height, plan.depth };
      WallDefinition style{ .m_outside = std::string{ plan.outside },
                            .m_inside = std::string{ plan.inside } };
      if ( windowSpacing > 0 )
        style.m_openings.push_back( { .m_type = OpeningDefinition::Type::Window,
                                      .m_at = -windowSpacing,
                                      .m_sill = sill } );
      if ( front )
        style.m_openings.push_back(
            { .m_type = OpeningDefinition::Type::Door,
              .m_width = plan.entry,
              .m_height = type == Building::Barn ? 2.85F : 2.31F } );
      if ( windowSpacing > 0 )
        style.m_openings.push_back( { .m_type = OpeningDefinition::Type::Window,
                                      .m_at = windowSpacing,
                                      .m_sill = sill } );
      style.m_size = { width, plan.height, .24F };
      return site.facade( style, world( base ), yaw + turn, centre, size,
                          front || ( sideWall && windowSpacing > 0 ) );
    }

    auto shell() -> EntityId
    {
      const bool paved = type == Building::Station || type == Building::Barn;
      floor( paved ? "pavers" : "floorboards", { plan.width, .02F, plan.depth },
             {} );
      const float spacing =
          type == Building::Barn ? 0.F : ( plan.width + plan.entry ) * .25F;
      const auto front =
          wall( { 0, 0, z }, 0, plan.width, spacing, .78F, true );
      const auto rear = wall( { 0, 0, -z }, 2 * quarterTurn, plan.width + .24F,
                              .59F * x, .82F );
      for ( const float sign : { -1.F, 1.F } )
      {
        const float turn = sign * quarterTurn;
        const auto flank = wall( { sign * x, 0, 0 }, turn, plan.depth - .24F,
                                 sign == side ? .45F * z : 0, .81F );
        if ( sign == side )
          site.detail(
              "vine",
              world( { sign * ( x + .161F ), plan.height - 1.44F, -z * .62F } ),
              yaw + turn, flank );
        for ( const float end : { -z, z } )
          post( "beam", { .21F, plan.height + .12F, .21F },
                { sign * x, plan.height * .5F, end }, Kind::Planks,
                end == z ? front : rear );
      }
      return front;
    }

    auto roof() -> std::optional< glm::vec3 >
    {
      const auto h = plan.height, w = plan.width;
      if ( type == Building::Station )
      {
        cover( "pavers", { w + .65F, .22F, plan.depth + .64F }, { 0, h, 0 } );
        cover( "tin", { w + .44F, .25F, .23F }, { 0, h + .14F, z + .21F } );
        cover( "tin", { w + .6F, .2F, 3.8F }, { 0, 2.72F, z + 1.76F }, .055F );
        return {};
      }
      const auto pitch = std::atan2( plan.rise, z );
      const float run = std::hypot( z, plan.rise ) + .47F;
      const std::shared_ptr< const engine::game::Model > gable =
          site.assets.loadModel( plan.gable );
      for ( const float sign : { -1.F, 1.F } )
      {
        const glm::vec3 midpoint{ 0,
                                  h + plan.rise - run * .5F * std::sin( pitch ),
                                  sign * run * .5F * std::cos( pitch ) };
        cover( type == Building::Farm ? "shingles" : "tin",
               { w + .9F, .16F, run }, midpoint, sign * pitch );
        cover( "beam", { w + .9F, .18F, .16F },
               { 0, h - .18F, sign * ( z + .37F ) } );
        for ( const float edge : { -1.F, 1.F } )
          cover( "beam", { .12F, .22F, run + .04F },
                 midpoint + glm::vec3{ edge * ( x + .43F ), 0, 0 },
                 sign * pitch );
        panels.push_back(
            { .m_model = gable,
              .m_transform = {
                  .m_position = world(
                      { sign * ( x + .035F ),
                        h - .06F + .5F * gable->naturalDimensions().y, 0 } ),
                  .m_rotation =
                      glm::angleAxis( yaw + sign * quarterTurn, up ) } } );
      }
      cover( "iron", { w + 1, .16F, .27F }, { 0, h + plan.rise + .045F, 0 } );
      if ( type != Building::Barn )
      {
        const glm::vec3 chimney{ side * ( x - 1.28F ), h + plan.rise - .09F,
                                 .89F };
        cover( "masonry", { .66F, 2.4F, .69F }, chimney );
        cover( "brick", { .84F, .19F, .87F }, chimney + 1.17F * up );
        cover( "iron", { .47F, .08F, .48F }, chimney + 1.29F * up );
        return world( chimney + 1.33F * up );
      }
      return {};
    }

    auto porch() -> void
    {
      floor( "floorboards", { 7.04F, .052F, 1.83F }, { 0, .015F, z + .9F } );
      const float edge = z + 1.56F;
      cover( "shingles", { 7.24F, .12F, 2.1F }, { 0, 2.55F, z + .91F }, .184F );
      cover( "beam", { 6.86F, .14F, .15F }, { 0, 2.315F, edge } );
      for ( int beam = 0; beam < 12; ++beam )
        cover(
            "beam", { .097F, .097F, 1.71F },
            { .6F * ( static_cast< float >( beam ) - 5.5F ), 2.465F, z + .88F },
            .177F );
      for ( const float sign : { -1.F, 1.F } )
      {
        for ( const float offset : { .98F, 3.24F } )
          item( "porch-post.uv-1m", { sign * offset, .025F, edge }, 0,
                Kind::Planks );
        for ( const float offset : { 1.545F, 2.675F } )
        {
          const auto rail =
              item( "porch-rail.uv-1m", { sign * offset, .155F, edge }, 0,
                    Kind::Planks );
          if ( sign < 0 && offset > 2 )
            site.detail( "vine", world( { -2.88F, .46F, edge + .1F } ), yaw,
                         rail );
        }
        item( "packing-case.uv-1m", { sign * 2.64F, .035F, z + .74F },
              .11F * sign, Kind::Planks, "rail" );
      }
    }

    auto entranceLamp() -> void
    {
      // Locate the bracket once, before the door trim is added.
      const float across = plan.entry * .5F + .26F;
      constexpr float base = 1.46F, bracket = base + .511F;
      const auto hit =
          site.level.traceSegment( world( { across, bracket, z + .2F } ),
                                   world( { across, bracket, z } ) );
      if ( !hit )
        throw std::logic_error( "No wall at entrance lamp bracket" );
      const auto& wall = site.level.state( hit->m_entityId ).m_transform;
      const auto anchor = glm::conjugate( wall.m_rotation ) *
                          ( hit->m_point - wall.m_position );
      const auto model = site.assets.loadModel( "wall-lamp" );
      const auto half = .5F * model->naturalDimensions();
      const auto offset = glm::vec3{ 0, base + half.y - bracket, half.z };
      auto fixture =
          std::make_unique< WallFixture >( model, glm::vec2{ anchor } );
      const auto id = fixture->id();
      site.level.add( std::move( fixture ) );
      site.level.addChild( hit->m_entityId, id,
                           { .m_position = anchor + offset } );

      auto light = std::make_unique< Light >(
          LightSettings{ .m_color = { 1, .46F, .155F },
                         .m_intensity = 1.42F,
                         .m_radius = 4.14F,
                         .m_considersLightBlocking = false },
          TransformState{}, UpdatePolicy::Never );
      const auto source = light->id();
      site.level.add( std::move( light ) );
      site.level.addChild( id, source,
                           { .m_position = { -.03F, .26F - half.y, .46F } } );
    }

    auto entrance( EntityId front ) -> void
    {
      entranceLamp();
      if ( type == Building::Barn )
      {
        for ( const float sign : { -1.F, 1.F } )
          item( "barn-door.uv-1m", { sign * 2.59F, .02F, z + .29F }, 0,
                Kind::Planks, {}, front );
        site.detail( "rag", world( { 0, 2.72F, z + .53F } ), yaw, front );
      }
      else
        item( "door-frame.uv-1m", { 0, 0, z + .045F }, 0, Kind::Planks, {},
              front );
      if ( type == Building::Farm )
        porch();
      if ( type == Building::Station )
      {
        site.detail( "placard", world( { 0, plan.height - .9F, z + .27F } ),
                     yaw, front );
        for ( const float sign : { -1.F, 1.F } )
        {
          item( "fuel-pump", { sign * 2.28F, 0, z + 3.26F }, 0, Kind::Metal );
          post( "iron", { .15F, 2.65F, .15F },
                { sign * ( x - .22F ), 1.31F, z + 3.33F }, Kind::Metal );
        }
      }
      site.detail( "vine", world( { x - .66F, plan.height - 1.55F, z + .19F } ),
                   yaw, front );
      site.light( world( { -1.13F, 1.86F, -.81F } ), { 1, .55F, .27F }, 2.6F,
                  6.8F );
      site.level.add( std::make_unique< Light >(
          LightSettings{ .m_type = LightType::Spot,
                         .m_color = { 1, .55F, .23F },
                         .m_intensity = 2.65F,
                         .m_radius = 6.4F,
                         .m_openingAngle = 2.26F },
          TransformState{
              .m_position = world( { 0, 2.13F, z + .56F } ),
              .m_rotation =
                  rotation * glm::angleAxis( 1.F, glm::vec3{ 1, 0, 0 } ) },
          UpdatePolicy::Never ) );
    }

    auto furnishLegacyHouse() -> void
    {
      if ( type == Building::Barn )
      {
        item( "workbench.uv-1m", { 0, .01F, .87F - z }, 0, Kind::Planks );
        item( "lockbox", { -2.15F, .01F, -2.36F }, -1, Kind::Metal );
        for ( const float sign : { -1.F, 1.F } )
        {
          item( "woodpile", { 3.9F * sign, .01F, -1 }, quarterTurn,
                Kind::Planks );
          item( "drum", { 3.5F * sign, .01F, .27F }, .4F, Kind::Metal );
          item( "packing-case.uv-1m", { 2.66F * sign, .01F, 2.64F }, .28F,
                Kind::Planks, "rail" );
          item( "packing-case.uv-1m", { 3.75F * sign, .01F, 2.65F }, 0,
                Kind::Planks, "beam" );

          const auto crate = site.assets.loadModel( "packing-case.uv-1m" );
          auto upper = ModelEntity::initialState( *crate );
          const float height = upper.m_geometry.m_dimensions.y;
          upper.m_transform.m_position =
              world( { 3.66F * sign, .01F + 1.5F * height, 2.65F } );
          upper.m_transform.m_rotation = glm::angleAxis( yaw + .1F, up );
          upper.m_physics.m_mass = 10.F;
          upper.m_appearance.m_castsShadow = true;
          upper.m_appearance.m_materialOverride =
              site.assets.loadMaterial( "rail" );
          site.addProp( crate, std::move( upper ), Kind::Planks );
        }
        return;
      }
      if ( type == Building::Station )
      {
        item( "workbench.uv-1m", { 1.58F, .01F, .24F }, 0, Kind::Planks,
              "rail" );
        item( "drum", { -2.71F, .01F, .55F }, .4F, Kind::Metal );
        item( "lockbox", { -2, .01F, -1.89F }, -1.04F, Kind::Metal );
      }
      else
      {
        item( "cot", { .94F - x, .01F, 1.46F - z } );
        item( "club-chair", { x - .98F, .01F, .03F }, -2.18F );
        item( "woodstove", { 1 - x, .01F, z - .95F }, .62F, Kind::Metal );
      }
      item( "dresser", { x - .98F, .01F, .83F - z }, -1.32F );
      item( "seat.uv-1m", { -.17F, .01F, 1.73F - z }, .12F, Kind::Planks );
      const auto bench =
          item( "workbench.uv-1m", { 0, .01F, .82F - z }, 0, Kind::Planks );
      site.detail( "lamp", world( { -.87F, .91F, .91F - z } ), .78F, bench );
      site.light( world( { -.87F, 1.28F, 1.05F - z } ), { 1, .42F, .125F },
                  1.58F, 2.72F, bench );
    }
  };
  auto LevelBuilder::house( Building kind, glm::vec3 foundation, float yaw,
                            bool legacyFurniture ) -> EntityId
  {
    return House{ *this, kind, foundation, yaw }.assemble( legacyFurniture );
  }
}  // namespace chaingore
