#pragma once

#include <cmath>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "chaingore/player.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "engine/game/group_entity.h"
#include "engine/game/light.h"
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

    House( Scenery& scene, const Player& player, Kind kind, glm::vec3 center,
           float yaw )
        : m_scene{ scene },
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

      auto shell = std::make_unique< engine::game::GroupEntity >();
      shell->setPosition( center );
      shell->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      m_shell = shell.get();
      scene.level().add( std::move( shell ) );
      walls( player );
      roof();
      entrance();
      furnish();
    }

  private:
    Scenery& m_scene;
    glm::vec3 m_center;
    float m_yaw;
    Kind m_kind;
    float m_side;
    float m_width{ 8 }, m_depth{ 6 }, m_height{ 2.9F }, m_rise{ 1.62F },
        m_entry{ 1.8F };
    std::string_view m_outside{ "farmhouse" }, m_inside{ "wallpaper" };
    engine::game::GroupEntity* m_shell{};

    [[nodiscard]] auto world( glm::vec3 p ) const -> glm::vec3
    {
      return m_center + ( m_yaw == 0.0F ? p : glm::vec3{ p.z, p.y, -p.x } );
    }

    auto cover( std::string_view surface, glm::vec3 size, glm::vec3 p,
                float pitch = 0.0F ) -> void
    {
      m_shell->attachChild(
          m_scene.box( surface, size, world( p ), { pitch, m_yaw, 0 } ) );
    }

    auto detail( std::string_view id, glm::vec3 p, std::string_view material,
                 float turn = 0.0F ) -> void
    {
      auto& item = m_scene.prop( id, world( p ), m_yaw + turn, material );
      m_shell->attachChild( item );
    }

    auto walls( const Player& player ) -> void
    {
      using engine::game::CollisionShape;
      const float x = m_width * .5F, z = m_depth * .5F, h = m_height * .5F;
      const float wing = ( m_width - m_entry ) * .5F;
      const bool paved = m_kind == Kind::Station || m_kind == Kind::Barn;
      auto floor = std::make_unique< HouseFloor >(
          m_scene.boxModel( paved ? "pavers" : "floorboards",
                            { m_width, .02F, m_depth }, 2.1F ),
          *m_shell, player );
      floor->setPosition( m_center );
      floor->setRotation( { 0, m_yaw, 0 } );
      floor->setUpdatePolicy( engine::game::UpdatePolicy::Never );
      floor->setCastsShadow( false );

      std::vector< CollisionShape > shapes{
          { .m_dimensions = { m_width, .02F, m_depth } },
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
      // Two meshes, one physical wall. Only the near walls disappear on entry.
      const auto wall = [ & ]( glm::vec3 p, glm::vec3 normal, float width,
                               bool nearWall ) -> void
      {
        const glm::vec3 span = normal.x == 0.0F
                                   ? glm::vec3{ width, m_height, 0 }
                                   : glm::vec3{ 0, m_height, width };
        const auto axis = glm::abs( normal );
        shapes.push_back(
            { .m_position = p, .m_dimensions = span + axis * .24F } );
        auto& outside =
            m_scene.box( m_outside, span + axis * .16F,
                         world( p + normal * .04F ), { 0, m_yaw, 0 }, 2.24F );
        auto& lining =
            m_scene.box( m_inside, span + axis * .08F,
                         world( p - normal * .08F ), { 0, m_yaw, 0 }, 2.24F );
        if ( nearWall )
        {
          m_shell->attachChild( outside );
          m_shell->attachChild( lining );
        }
      };
      wall( { 0, h, -z }, { 0, 0, -1 }, m_width + .24F, false );
      for ( const float s : { -1.0F, 1.0F } )
      {
        wall( { s * x, h, 0 }, { s, 0, 0 }, m_depth - .24F, s == m_side );
        wall( { s * ( x - wing * .5F ), h, z }, { 0, 0, 1 }, wing, true );
        for ( const float end : { -z, z } )
          cover( "beam", { .21F, m_height + .12F, .21F }, { s * x, h, end } );
        auto& skirting = m_scene.box( "beam", { .09F, .24F, m_depth - .23F },
                                      world( { s * ( x - .15F ), .12F, 0 } ),
                                      { 0, m_yaw, 0 } );
        if ( s == m_side )
          m_shell->attachChild( skirting );
        cover( "masonry", { wing, .39F, .28F },
               { s * ( x - wing * .5F ), .19F, z } );
        cover( "masonry", { .29F, .39F, m_depth - .2F }, { s * x, .19F, 0 } );
      }
      const float lintel = m_kind == Kind::Barn ? 2.85F : 2.31F;
      cover( m_outside, { m_entry, m_height - lintel, .24F },
             { 0, ( m_height + lintel ) * .5F, z } );
      floor->setCollisionShapes( std::move( shapes ) );
      m_scene.level().add( std::move( floor ) );
      for ( const float s : { -1.0F, 1.0F } )
      {
        detail( "sash", { m_side * ( x + .138F ), .81F, s * z * .45F },
                s < 0 ? "shutter" : "candle-window", m_side * quarterTurn );
        m_scene.prop( "sash", world( { s * x * .59F, .82F, -z + .141F } ),
                      m_yaw, "candle-window" );
      }
      m_scene.box( "beam", { m_width - .25F, .23F, .08F },
                   world( { 0, .12F, -z + .15F } ), { 0, m_yaw, 0 } );
      detail( "vine", { m_side * ( x + .161F ), m_height - 1.44F, -z * .62F },
              "ivy", m_side * quarterTurn );
    }

    auto roof() -> void
    {
      const float x = m_width * .5F, z = m_depth * .5F;
      if ( m_kind == Kind::Station )
      {
        cover( "pavers", { m_width + .65F, .22F, m_depth + .64F },
               { 0, m_height, 0 } );
        cover( "tin", { m_width + .44F, .25F, .23F },
               { 0, m_height + .14F, z + .21F } );
        detail( "placard", { 0, m_height - .9F, z + .27F }, "gas-sign" );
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
        cover( roof, { m_width + .9F, .16F, length }, p, s * pitch );
        detail( gable, { s * ( x + .035F ), m_height - .06F, 0 },
                m_kind == Kind::Barn ? "redwood" : "rail", s * quarterTurn );
        cover( "beam", { m_width + .9F, .18F, .16F },
               { 0, m_height - .18F, s * ( z + .37F ) } );
        for ( const float side : { -1.0F, 1.0F } )
          cover( "beam", { .12F, .22F, length + .04F },
                 p + glm::vec3{ side * ( x + .43F ), 0, 0 }, s * pitch );
      }
      cover( "iron", { m_width + 1, .16F, .27F },
             { 0, m_height + m_rise + .045F, 0 } );
      if ( m_kind != Kind::Barn )
      {
        const glm::vec3 chimney{ m_side * ( x - 1.28F ),
                                 m_height + m_rise - .09F, .89F };
        cover( "masonry", { .66F, 2.4F, .69F }, chimney );
        cover( "brick", { .84F, .19F, .87F },
               chimney + glm::vec3{ 0, 1.17F, 0 } );
        cover( "iron", { .47F, .08F, .48F },
               chimney + glm::vec3{ 0, 1.29F, 0 } );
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
          detail( "barn-door", { s * 2.59F, .02F, z + .29F }, "redwood" );
        detail( "rag", { 0, 2.72F, z + .53F }, "pennant" );
      }
      else
      {
        detail( "door-frame", { 0, 0, z + .045F }, "beam" );
        for ( const float s : { -1.0F, 1.0F } )
          detail( "sash", { s * x * .64F, .78F, z + .147F },
                  s < 0 ? "candle-window" : "shutter" );
      }

      if ( m_kind == Kind::Farm )
      {
        m_scene
            .box( "floorboards", { 7.04F, .052F, 1.83F },
                  world( { 0, .015F, z + .9F } ), { 0, m_yaw, 0 } )
            .setCastsShadow( false );
        cover( "shingles", { 7.24F, .12F, 2.1F }, { 0, 2.55F, z + .91F },
               .184F );
        detail( "veranda", { 0, .025F, z + .88F }, "beam" );
        detail( "vine", { -2.88F, .94F, z + 1.97F }, "ivy" );
        for ( const float s : { -1.0F, 1.0F } )
          m_scene.prop( "packing-case", world( { s * 2.64F, .035F, z + .74F } ),
                        m_yaw + .11F * s, "rail", { .84F, .72F, .84F } );
      }
      if ( station )
      {
        cover( "tin", { m_width + .6F, .2F, 3.8F }, { 0, 2.72F, z + 1.76F },
               .055F );
        for ( const float s : { -1.0F, 1.0F } )
        {
          cover( "iron", { .15F, 2.65F, .15F },
                 { s * ( x - .22F ), 1.31F, z + 3.33F } );
          m_scene.prop( "fuel-pump-scripted",
                        world( { s * 2.28F, .0F, z + 3.26F } ), m_yaw, {},
                        { .74F, 1.62F, .74F } );
        }
      }

      detail( "vine", { x - .66F, m_height - 1.55F, z + .19F }, "ivy" );
      detail( "lamp", { m_entry * .5F + .26F, 1.46F, z + .34F }, "lantern" );
      m_scene.light( LightType::Point, { 1, .46F, .155F }, 1.42F,
                     world( { m_entry * .5F + .23F, 1.72F, z + .75F } ),
                     4.14F );
      auto& spill = m_scene.light( LightType::Spot, { 1, .55F, .23F }, 2.65F,
                                   world( { 0, 2.13F, z + .56F } ), 6.4F,
                                   { 1.0F, m_yaw, 0 }, true );
      spill.setOpeningAngle( 2.26F );
      m_scene.light( LightType::Point, { 1, .55F, .27F }, 2.3F,
                     world( { -1.13F, 1.86F, -.81F } ), 6.8F );
    }

    auto furnish() -> void
    {
      const float x = m_width * .5F, z = m_depth * .5F;
      const auto prop = [ & ]( std::string_view id, float u, float v,
                               float turn, glm::vec3 shape,
                               std::string_view surface = {} ) -> void
      {
        m_scene.prop( id, world( { u, .01F, v } ), m_yaw + turn, surface,
                      shape );
      };
      if ( m_kind == Kind::Barn )
      {
        prop( "workbench", 0, -z + .87F, 0, { 2.4F, .88F, .83F }, "beam" );
        for ( const float s : { -1.0F, 1.0F } )
        {
          prop( "woodpile", s * 3.9F, -1, quarterTurn, { 1.27F, .92F, .98F },
                "beam" );
          prop( "drum", s * 3.5F, .27F, .4F, { .68F, .92F, .64F } );
          prop( "packing-case", s * 2.66F, 2.64F, .28F, { .85F, .72F, .85F },
                "rail" );
          prop( "packing-case", s * 3.75F, 2.65F, 0, { .85F, .72F, .85F },
                "beam" );
          m_scene.prop( "packing-case", world( { s * 3.66F, .77F, 2.65F } ),
                        m_yaw + .1F, "rail" );
        }
        prop( "lockbox", -2.15F, -2.36F, -1.0F, { .71F, .54F, .56F } );
        return;
      }
      if ( m_kind != Kind::Station )
      {
        prop( "cot", -x + .94F, -z + 1.46F, 0, { 1.03F, .8F, 2.04F } );
        prop( "club-chair", x - .98F, .03F, -2.18F, { .95F, 1, .86F } );
        prop( "woodstove", -x + 1, z - .95F, .62F, { .91F, 1.05F, .81F } );
      }
      else
      {
        prop( "workbench", 1.58F, .24F, 0, { 2.4F, .88F, .83F }, "rail" );
        prop( "drum", -2.71F, .55F, .4F, { .68F, .92F, .64F } );
        prop( "lockbox", -2, -1.89F, -1.04F, { .8F, .6F, .61F } );
      }
      prop( "dresser", x - .98F, -z + .83F, -1.32F, { .9F, 1.12F, .77F } );
      prop( "workbench", 0, -z + .82F, 0, { 2.4F, .88F, .83F }, "beam" );
      prop( "seat", -.17F, -z + 1.73F, .12F, { 1.58F, .5F, .49F }, "rail" );
      m_scene.prop( "lamp", world( { -.87F, .91F, -z + .91F } ), .78F,
                    "lantern" );
    }
  };
}  // namespace chaingore
