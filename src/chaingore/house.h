#pragma once

#include <cmath>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/player.h"
#include "destructible_wall.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "engine/game/group_entity.h"
#include "engine/game/light.h"
#include "engine/game/model_entity.h"
#include "house_floor.h"
#include "scenery.h"

namespace chaingore
{
  // Build in house-local metres. The open doorway faces local +Z.
  class House
  {
  public:
    enum class Kind : std::uint8_t
    {
      Farm,
      Barn,
      Cabin,
      Station
    };

    House( Scenery& scenery, const Player& player,
           const std::optional< glm::vec3 >& viewOffset, const bool& fadeRoofs,
           Kind kind, glm::vec3 center, float yaw )
        : m_scenery{ scenery },
          m_center{ center },
          m_yaw{ yaw },
          m_kind{ kind },
          m_side{ yaw == 0.0F ? 1.0F : -1.0F }
    {
      if ( kind == Kind::Barn )
      {
        m_width = 10;
        m_depth = 8;
        m_height = 3.65F;
        m_rise = 2.25F;
        m_entry = 3.2F;
        m_outside = "byre";
        m_inside = "stable";
      }
      else if ( kind == Kind::Cabin )
      {
        m_width = 6;
        m_depth = 5;
        m_height = 2.68F;
        m_rise = 1.32F;
        m_outside = "masonry";
        m_inside = "washroom";
      }
      else if ( kind == Kind::Station )
      {
        m_outside = "limewash";
        m_inside = "washroom";
      }

      m_shell = &createGroup();
      m_roof = &createGroup();
      m_front = &createGroup();
      m_shell->attachChild( *m_front );
      walls( player, viewOffset, fadeRoofs );
      roof();
      furnish();
    }

    auto perch( engine::game::ModelEntity& bird, float along ) const -> void
    {
      const float height = m_height + m_rise + .125F;
      bird.setPosition(
          world( { along, height + bird.naturalDimensions().y * .5F, 0 } ) );
      m_roof->attachChild( bird );
    }

  private:
    Scenery& m_scenery;
    glm::vec3 m_center;
    float m_yaw;
    Kind m_kind;
    float m_side;
    float m_width{ 8 }, m_depth{ 6 }, m_height{ 2.9F }, m_rise{ 1.62F },
        m_entry{ 1.8F };
    std::string_view m_outside{ "farmhouse" }, m_inside{ "wallpaper" };
    engine::game::GroupEntity* m_shell{};
    engine::game::GroupEntity* m_roof{};
    engine::game::GroupEntity* m_front{};
    DestructibleWall* m_rightWing{};

    auto createGroup() -> engine::game::GroupEntity&
    {
      auto node = std::make_unique< engine::game::GroupEntity >();
      node->setPosition( m_center );
      node->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      auto& result = *node;
      m_scenery.level().add( std::move( node ) );
      return result;
    }

    [[nodiscard]] auto world( glm::vec3 p ) const -> glm::vec3
    {
      return m_center + ( m_yaw == 0.0F ? p : glm::vec3{ p.z, p.y, -p.x } );
    }

    auto cover( engine::game::Entity& group, std::string_view surface, glm::vec3 size, glm::vec3 p,
                float pitch = 0.0F ) -> engine::game::ModelEntity&
    {
      auto& item = m_scenery.box( surface, size, world( p ), { pitch, m_yaw, 0 } );
      group.attachChild( item );
      return item;
    }

    auto detail( engine::game::Entity& group, std::string_view modelName,
                 glm::vec3 p, std::string_view material, float turn = 0.0F,
                 DestructibleWall* support = nullptr ) -> void
    {
      auto& item = m_scenery.prop( modelName, world( p ), m_yaw + turn, material );
      group.attachChild( item );
      if ( support )
        support->addDetail( item );
    }

    auto window( engine::game::Entity& group, DestructibleWall& panel,
                 glm::vec3 sill, float turn ) -> void
    {
      const float yaw = m_yaw + turn;
      auto& frame = m_scenery.prop( "casement", world( sill ), yaw, "beam" );
      group.attachChild( frame );
      auto& pane = m_scenery.breakable( "glass-pane", world( sill ), yaw,
                                        "old-glass", {}, FragmentKind::Glass );
      auto size = pane.naturalDimensions();
      size.z = .018F;
      pane.setPosition( frame.position() );
      pane.setCollisionShapes( { { .m_dimensions = size } } );
      pane.setCastsShadow( false );
      frame.attachChild( pane );
      panel.addWindow( frame, pane );
    }

    auto walls( const Player& player, const std::optional< glm::vec3 >& viewOffset,
                const bool& fadeRoofs ) -> void
    {
      using engine::game::CollisionShape;
      const float x = m_width * .5F, z = m_depth * .5F, h = m_height * .5F;
      const float wing = ( m_width - m_entry ) * .5F;
      const bool paved = m_kind == Kind::Station || m_kind == Kind::Barn;
      auto floor = std::make_unique< HouseFloor >(
          m_scenery.boxModel( paved ? "pavers" : "floorboards",
                              { m_width, .02F, m_depth }, 2.1F ),
          *m_shell, *m_roof, player, viewOffset, fadeRoofs );
      floor->setPosition( m_center );
      floor->setRotation( { 0, m_yaw, 0 } );
      floor->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      floor->setCastsShadow( false );

      std::vector< CollisionShape > shapes{
          { .m_dimensions = { m_width, .02F, m_depth },
            .m_receivesDecals = true },
          { .m_position = { 0, h, .28F },
            .m_dimensions = { m_width - .4F, m_height, m_depth + .5F },
            .m_blocking = false } };
      // Continue the same trigger out to the edge of the porch.
      const float porch = m_kind == Kind::Station ? 3.7F
                          : m_kind == Kind::Farm  ? 2.0F
                                                  : .85F;
      shapes.push_back( { .m_position = { 0, h, z + porch * .5F },
                          .m_dimensions = { m_entry + .4F, m_height, porch },
                          .m_blocking = false } );
      // Each panel owns its blocking shapes. The floor tracks the same
      // shapes for the camera. Only the lintel blocks above the doorway.
      const auto wall = [ & ]( engine::game::Entity& group, glm::vec3 p,
                               glm::vec3 normal,
                               float width ) -> DestructibleWall&
      {
        auto panel = std::make_unique< DestructibleWall >(
            m_scenery.boxModels(), world( p ), m_yaw, normal, width, m_height,
            m_outside, m_inside );
        auto& result = *panel;
        m_scenery.level().add( std::move( panel ) );
        group.attachChild( result );
        m_scenery.addDestructible( result );
        floor->addWallSection( group, p, result.dimensions(), &result );
        return result;
      };
      auto& back = createGroup();
      auto& rear = wall( back, { 0, h, -z }, { 0, 0, -1 }, m_width + .24F );
      rear.addLayer( "beam", { m_width - .25F, .23F, .08F }, { 0, .12F - h, .15F } );
      for ( const float s : { -1.0F, 1.0F } )
      {
        auto& side = createGroup();
        if ( s == m_side )
          m_shell->attachChild( side );
        auto& flank = wall( side, { s * x, h, 0 }, { s, 0, 0 }, m_depth - .24F );
        auto& front = wall( *m_front, { s * ( x - wing * .5F ), h, z }, { 0, 0, 1 }, wing );
        if ( s > 0 )
          m_rightWing = &front;
        auto& frontPost = cover( *m_front, "beam", { .21F, m_height + .12F, .21F }, { s * x, h, z } );
        auto& rearPost = cover( side, "beam", { .21F, m_height + .12F, .21F }, { s * x, h, -z } );
        front.addDetail( frontPost );
        rear.addDetail( rearPost );
        flank.addDetail( frontPost );
        flank.addDetail( rearPost );
        flank.addLayer( "beam", { .09F, .24F, m_depth - .23F },
                        { -s * .15F, .12F - h, 0 } );
        front.addLayer( "masonry", { wing, .39F, .28F }, { 0, .19F - h, 0 } );
        flank.addLayer( "masonry", { .29F, .39F, m_depth - .2F }, { 0, .19F - h, 0 } );
        window( back, rear, { s * x * .59F, .82F, -z }, 0 );
        if ( m_kind != Kind::Barn )
          window( *m_front, front, { s * ( x - wing * .5F ), .78F, z }, 0 );
        if ( s == m_side )
        {
          for ( const float end : { -1.0F, 1.0F } )
            window( side, flank, { s * x, .81F, end * z * .45F },
                    s * quarterTurn );
          detail( side, "vine", { s * ( x + .161F ), m_height - 1.44F, -z * .62F },
                  "ivy", s * quarterTurn, &flank );
        }
      }
      const float lintel = m_kind == Kind::Barn ? 2.85F : 2.31F;
      const glm::vec3 size{ m_entry, m_height - lintel, .24F };
      const glm::vec3 center{ 0, ( m_height + lintel ) * .5F, z };
      cover( *m_front, m_outside, size, center );
      floor->addWallSection( *m_front, center, size );
      shapes.push_back( { .m_position = center, .m_dimensions = size } );
      m_scenery.mark(
          "cobweb", world( { -x + .93F, m_height - .76F, z + .3F } ),
          world( { -x + .93F, m_height - .76F, z } ), { 1.42F, 1.38F } );
      m_scenery.mark( "grime", world( { x - 1.F, .75F, z + .3F } ),
                      world( { x - 1.F, .75F, z } ), { 1.64F, 1.48F } );
      entrance();
      floor->setCollisionShapes( std::move( shapes ) );
      m_scenery.level().add( std::move( floor ) );
    }

    auto roof() -> void
    {
      const float x = m_width * .5F, z = m_depth * .5F;
      if ( m_kind == Kind::Station )
      {
        cover( *m_roof, "pavers", { m_width + .65F, .22F, m_depth + .64F },
               { 0, m_height, 0 } );
        cover( *m_roof, "tin", { m_width + .44F, .25F, .23F },
               { 0, m_height + .14F, z + .21F } );
        detail( *m_front, "placard", { 0, m_height - .9F, z + .27F }, "gas-sign" );
        return;
      }

      const float pitch = std::atan2( m_rise, z );
      const float length = std::hypot( z, m_rise ) + .47F;
      const auto gable = m_kind == Kind::Barn    ? "gable-loft"
                         : m_kind == Kind::Cabin ? "gable-shed"
                                                 : "gable-lodge";
      const auto roof = m_kind == Kind::Farm ? "shingles" : "tin";
      for ( const float s : { -1.0F, 1.0F } )
      {
        const glm::vec3 p{ 0,
                           m_height + m_rise - length * .5F * std::sin( pitch ),
                           s * length * .5F * std::cos( pitch ) };
        cover( *m_roof, roof, { m_width + .9F, .16F, length }, p, s * pitch );
        m_roof->attachChild( m_scenery.prop(
            gable, world( { s * ( x + .035F ), m_height - .06F, 0 } ),
            m_yaw + s * quarterTurn, m_kind == Kind::Barn ? "redwood" : "rail" ) );
        cover( *m_roof, "beam", { m_width + .9F, .18F, .16F },
               { 0, m_height - .18F, s * ( z + .37F ) } );
        for ( const float side : { -1.0F, 1.0F } )
          cover( *m_roof, "beam", { .12F, .22F, length + .04F },
                 p + glm::vec3{ side * ( x + .43F ), 0, 0 }, s * pitch );
      }
      cover( *m_roof, "iron", { m_width + 1, .16F, .27F },
             { 0, m_height + m_rise + .045F, 0 } );
      if ( m_kind != Kind::Barn )
      {
        const glm::vec3 chimney{ m_side * ( x - 1.28F ),
                                 m_height + m_rise - .09F, .89F };
        cover( *m_roof, "masonry", { .66F, 2.4F, .69F }, chimney );
        cover( *m_roof, "brick", { .84F, .19F, .87F },
               chimney + glm::vec3{ 0, 1.17F, 0 } );
        cover( *m_roof, "iron", { .47F, .08F, .48F },
               chimney + glm::vec3{ 0, 1.29F, 0 } );
        m_scenery.smoke( *m_roof, world( chimney + glm::vec3{ 0, 1.33F, 0 } ) );
      }
    }

    auto entrance() -> void
    {
      using engine::game::LightType;
      const float x = m_width * .5F, z = m_depth * .5F;
      const bool barn = m_kind == Kind::Barn, station = m_kind == Kind::Station;
      if ( barn )
      {
        for ( const float s : { -1.0F, 1.0F } )
        {
          const glm::vec3 base{ s * 2.59F, .02F, z + .29F };
          auto& panel =
              m_scenery.breakable( "barn-door.uv-1m", world( base ), m_yaw,
                                   "redwood", { 1.794F, 2.78F, .212F } );
          m_front->attachChild( panel );
        }
        detail( *m_front, "rag", { 0, 2.72F, z + .53F }, "pennant" );
      }
      else
      {
        const glm::vec3 frame{ 0, 0, z + .045F };
        auto& jambs = m_scenery.breakable( "door-frame.uv-1m", world( frame ),
                                           m_yaw, "beam", {} );
        const float y = 1.17F - jambs.naturalDimensions().y * .5F;
        jambs.setCollisionShapes(
            { { .m_position = { -.96F, y, 0 },
                .m_dimensions = { .217F, 2.34F, .38F } },
              { .m_position = { .96F, y, 0 },
                .m_dimensions = { .217F, 2.34F, .38F } } } );
        m_front->attachChild( jambs );
      }

      if ( m_kind == Kind::Farm )
      {
        m_scenery
            .box( "floorboards", { 7.04F, .052F, 1.83F },
                  world( { 0, .015F, z + .9F } ), { 0, m_yaw, 0 } )
            .setCastsShadow( false );
        cover( *m_roof, "shingles", { 7.24F, .12F, 2.1F }, { 0, 2.55F, z + .91F },
               .184F );
        // A cutaway of the front wall must not take the porch with it.
        const float edge = z + 1.56F;
        cover( *m_roof, "beam", { 6.86F, .14F, .15F }, { 0, 2.315F, edge } );
        for ( int i = 0; i < 12; ++i )
          cover(
              *m_roof, "beam", { .097F, .097F, 1.71F },
              { ( static_cast< float >( i ) - 5.5F ) * .6F, 2.465F, z + .88F },
              .177F );
        for ( const float s : { -1.F, 1.F } )
        {
          for ( const float u : { .98F, 3.24F } )
            m_scenery.breakable( "porch-post.uv-1m",
                                 world( { s * u, .025F, edge } ), m_yaw, "beam",
                                 { .18F, 2.3F, .18F } );
          for ( const float u : { 1.545F, 2.675F } )
          {
            auto& railing = m_scenery.breakable(
                "porch-rail.uv-1m", world( { s * u, .155F, edge } ), m_yaw,
                "beam", { 1.13F, .81F, .15F } );
            if ( s < 0 && u > 2.F )
              railing.attachChild(
                  m_scenery.prop( "vine", world( { -2.88F, .46F, edge + .1F } ),
                                  m_yaw, "ivy" ) );
          }
          m_scenery.breakable( "packing-case.uv-1m",
                               world( { s * 2.64F, .035F, z + .74F } ),
                               m_yaw + .11F * s, "rail", { .84F, .72F, .84F } );
        }
      }
      if ( station )
      {
        cover( *m_roof, "tin", { m_width + .6F, .2F, 3.8F }, { 0, 2.72F, z + 1.76F },
               .055F );
        for ( const float s : { -1.0F, 1.0F } )
        {
          const glm::vec3 post{ s * ( x - .22F ), 1.31F, z + 3.33F };
          const glm::vec3 size{ .15F, 2.65F, .15F };
          m_scenery.post( "iron", world( post ), m_yaw, size );
          m_scenery.breakable( "fuel-pump",
                               world( { s * 2.28F, .0F, z + 3.26F } ), m_yaw,
                               {}, { .74F, 1.62F, .74F }, FragmentKind::Metal );
        }
      }

      detail( *m_front, "vine", { x - .66F, m_height - 1.55F, z + .19F }, "ivy", 0, m_rightWing );
      auto& lamp = m_scenery.prop(
          "lamp", world( { m_entry * .5F + .26F, 1.46F, z + .34F } ), m_yaw,
          "lantern" );
      m_front->attachChild( lamp );
      m_rightWing->addDetail( lamp );
      auto& glow = m_scenery.light(
          LightType::Point, { 1, .46F, .155F }, 1.42F,
          world( { m_entry * .5F + .23F, 1.72F, z + .75F } ), 4.14F );
      auto& spill = m_scenery.light( LightType::Spot, { 1, .55F, .23F }, 2.65F,
                                     world( { 0, 2.13F, z + .56F } ), 6.4F,
                                     { 1.0F, m_yaw, 0 }, true );
      spill.setOpeningAngle( 2.26F );
      lamp.attachChild( glow );
      lamp.attachChild( spill );
      m_scenery.light( LightType::Point, { 1, .55F, .27F }, 2.3F,
                       world( { -1.13F, 1.86F, -.81F } ), 6.8F );
    }

    auto furnish() -> void
    {
      const float x = m_width * .5F, z = m_depth * .5F;
      const auto prop =
          [ & ]( std::string_view modelName, float u, float v, float turn,
                 glm::vec3 shape, std::string_view surface = {},
                 FragmentKind kind = FragmentKind::Wood ) -> Breakable&
      {
        return m_scenery.breakable( modelName, world( { u, .01F, v } ),
                                    m_yaw + turn, surface, shape, kind );
      };
      if ( m_kind == Kind::Barn )
      {
        prop( "workbench.uv-1m", 0, -z + .87F, 0, { 2.4F, .88F, .83F },
              "beam" );
        for ( const float s : { -1.0F, 1.0F } )
        {
          prop( "woodpile", s * 3.9F, -1, quarterTurn, { 1.27F, .92F, .98F },
                "beam" );
          prop( "drum", s * 3.5F, .27F, .4F, { .68F, .92F, .64F }, {},
                FragmentKind::Metal );
          prop( "packing-case.uv-1m", s * 2.66F, 2.64F, .28F,
                { .85F, .72F, .85F }, "rail" );
          auto& stack = prop( "packing-case.uv-1m", s * 3.75F, 2.65F, 0,
                              { .85F, .72F, .85F }, "beam" );
          stack.attachChild( m_scenery.prop(
              "packing-case.uv-1m", world( { s * 3.66F, .77F, 2.65F } ),
              m_yaw + .1F, "rail" ) );
        }
        prop( "lockbox", -2.15F, -2.36F, -1.0F, { .71F, .54F, .56F }, {},
              FragmentKind::Metal );
        return;
      }
      if ( m_kind != Kind::Station )
      {
        prop( "cot", -x + .94F, -z + 1.46F, 0, { 1.03F, .8F, 2.04F } );
        prop( "club-chair", x - .98F, .03F, -2.18F, { .95F, 1, .86F } );
        prop( "woodstove", -x + 1, z - .95F, .62F, { .91F, 1.05F, .81F }, {},
              FragmentKind::Metal );
      }
      else
      {
        prop( "workbench.uv-1m", 1.58F, .24F, 0, { 2.4F, .88F, .83F }, "rail" );
        prop( "drum", -2.71F, .55F, .4F, { .68F, .92F, .64F }, {},
              FragmentKind::Metal );
        prop( "lockbox", -2, -1.89F, -1.04F, { .8F, .6F, .61F }, {},
              FragmentKind::Metal );
      }
      prop( "dresser", x - .98F, -z + .83F, -1.32F, { .9F, 1.12F, .77F } );
      auto& bench = prop( "workbench.uv-1m", 0, -z + .82F, 0,
                          { 2.4F, .88F, .83F }, "beam" );
      prop( "seat.uv-1m", -.17F, -z + 1.73F, .12F, { 1.58F, .5F, .49F },
            "rail" );
      auto& lamp = m_scenery.prop( "lamp", world( { -.87F, .91F, -z + .91F } ),
                                   .78F, "lantern" );
      bench.attachChild( lamp );
      lamp.attachChild( m_scenery.light(
          engine::game::LightType::Point, { 1.F, .42F, .125F }, 1.58F,
          world( { -.87F, 1.28F, -z + 1.05F } ), 2.72F ) );
    }
  };
}  // namespace chaingore
