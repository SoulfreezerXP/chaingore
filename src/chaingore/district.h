#pragma once

#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <random>
#include <utility>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/player.h"
#include "chaingore/targeting.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/particle_emitter.h"
#include "gore.h"
#include "house.h"
#include "melee.h"
#include "scenery.h"
#include "shambler.h"
#include "wildlife.h"

namespace chaingore
{
  class District
  {
    static constexpr int side = 15;
    static constexpr int tilesPerBatch = 3;
    static_assert( side % tilesPerBatch == 0 );
    static constexpr int terrainBatches = side * side / tilesPerBatch;

  public:
    static constexpr int batchCount = terrainBatches + 5;

    static constexpr glm::vec3 farmhouse{ 141.8F, 0, 151 };
    static constexpr glm::vec3 spawnPoint =
        farmhouse + glm::vec3{ .07F, 0, .24F };
    static constexpr glm::vec3 sawPosition =
        farmhouse + glm::vec3{ -2.15F, 1.08F, -.16F };
    [[nodiscard]] auto boss() const -> const Shambler*
    {
      return m_boss;
    }

    District( engine::game::Level& level,
              engine::game::AssetManagerInterface& assetManager,
              Destruction& destruction, Player& player,
              const LevelSounds& sounds, Targeting& focus,
              const std::optional< glm::vec3 >& viewOffset,
              const bool& fadeRoofs, std::mt19937::result_type seed )
        : m_scenery{ level, assetManager, destruction },
          m_assetManager{ assetManager },
          m_player{ player },
          m_sounds{ sounds },
          m_focus{ focus },
          m_viewOffset{ viewOffset },
          m_fadeRoofs{ fadeRoofs },
          m_random{ seed }
    {
    }

    // Advance one construction batch. Preserve creation order and the
    // random sequence across ticks so the same seed gives the same level.
    auto buildNext() -> int
    {
      if ( m_buildStep == batchCount )
        return batchCount;
      if ( m_buildStep == 0 )
        lights();
      else if ( m_buildStep <= terrainBatches )
        landscapeBatch( m_buildStep - 1 );
      else if ( m_buildStep == terrainBatches + 1 )
        perimeter();
      else if ( m_buildStep == terrainBatches + 2 )
        farmyard();
      else if ( m_buildStep == terrainBatches + 3 )
        hamlets();
      else
        woodlandPatrols();

      return ++m_buildStep;
    }

  private:
    int m_buildStep{};

    auto lights() -> void
    {
      using engine::game::LightType;
      auto& shoulder = m_scenery.light(
          LightType::Point, { 1.F, .84F, .66F }, 1.24F,
          m_player.position() + glm::vec3{ -.36F, 1.16F, -.68F }, 2.85F );
      m_player.attachChild( shoulder );
      m_scenery.light( LightType::Ambient, { .60F, .66F, .86F }, .54F );
      m_scenery.light( LightType::Directional, { .69F, .8F, 1 }, .65F, {}, 0,
                       { 1.53F, -.42F, 0 }, true );
    }

    Scenery m_scenery;
    engine::game::AssetManagerInterface& m_assetManager;
    Player& m_player;
    const LevelSounds& m_sounds;
    Targeting& m_focus;
    const Shambler* m_boss{};
    const std::optional< glm::vec3 >& m_viewOffset;
    const bool& m_fadeRoofs;
    std::mt19937 m_random;

    auto between( float low, float high ) -> float
    {
      return std::uniform_real_distribution< float >{ low, high }( m_random );
    }

    auto verge( glm::vec3 base ) -> void
    {
      m_scenery
          .breakable( "tufts", base, between( -1.3F, 1.3F ), "grass-tuft", {},
                      FragmentKind::Leaves )
          .setCastsShadow( false );
      if ( between( 0, 1 ) < .64F )
        m_scenery
            .breakable( "weeds", base + glm::vec3{ .41F, 0, .26F },
                        between( -.5F, .5F ), "yarrow", {},
                        FragmentKind::Leaves )
            .setCastsShadow( false );
    }

    auto pine( glm::vec3 base, float yaw ) -> void
    {
      auto& tree = m_scenery.tree( "black-pine", base, yaw,
                                   { .48F, 3.4F, .48F }, "rail" );
      tree.setMaterialOverride( m_assetManager.loadMaterial( "pine" ) );
      m_scenery.breakable( "thicket", base, yaw, "bramble", {},
                           FragmentKind::Leaves );
    }

    auto serviceLamp( glm::vec3 base, float yaw, glm::vec3 color ) -> void
    {
      const glm::vec3 facing{ std::sin( yaw ), 0, std::cos( yaw ) };
      const auto pivot =
          m_assetManager.loadModel( "work-light" )->localCenter();
      auto& fixture =
          m_scenery.breakable( "work-light", base + pivot.z * facing, yaw, {},
                               {}, FragmentKind::Metal );
      fixture.setCollisionShapes(
          { { .m_position = { 0, 0, -pivot.z },
              .m_dimensions = { .18F, 2.68F, .18F } } } );
      // Position the source just in front of the cage, in the post's local +Z.
      const auto offset = .84F * facing + glm::vec3{ 0, 2.07F, 0 };
      auto& light = m_scenery.light( engine::game::LightType::Point, color,
                                     2.9F, base + offset, 5.7F );
      fixture.attachChild( light );
    }

    auto tree( glm::vec3 base ) -> void
    {
      const auto variant = between( 0, 1 );
      const float yaw = between( -2 * quarterTurn, 2 * quarterTurn );
      if ( variant < .22F )
      {
        pine( base, yaw );
        return;
      }
      if ( variant < .49F )
        m_scenery.tree( "elder", base, yaw, { .52F, 3, .54F }, "elder-bark" );
      else if ( variant < .79F )
        m_scenery.tree( "sapling", base, yaw, { .43F, 2.7F, .42F },
                        "sapling-bark" );
      else
        m_scenery.tree( "ash", base, between( -3, 3 ), { .6F, 3, .6F },
                        "rail" );
      m_scenery.breakable( "thicket", base, between( -1, 1 ), "bramble", {},
                           FragmentKind::Leaves );
    }

    auto fence( glm::vec3 start, int sections, float yaw ) -> void
    {
      const glm::vec3 step{ 3 * std::cos( yaw ), 0, -3 * std::sin( yaw ) };
      for ( int i = 0; i < sections; ++i )
      {
        const auto p = start + step * static_cast< float >( i );
        m_scenery.breakable( "split-rail.uv-1m", p,
                             yaw + between( -.04F, .04F ), "rail",
                             { 3, 1.15F, .22F } );
        verge( p + glm::vec3{ .04F, 0, .36F } );
      }
    }

    auto landscapeBatch( int batch ) -> void
    {
      // The north-south roads meet the transverse lanes at nine settlements.
      constexpr float tile = 20;
      const auto road = []( int i ) -> bool
      {
        return i == 3 || i == 7 || i == 11;
      };
      const int z = batch * tilesPerBatch / side;
      const int start = batch * tilesPerBatch % side;
      for ( int x = start; x < start + tilesPerBatch; ++x )
      {
        const glm::vec3 center{ tile * ( static_cast< float >( x ) + .5F ), 0,
                                tile * ( static_cast< float >( z ) + .5F ) };
        const bool vertical = road( x ), horizontal = road( z );
        const bool forest = !vertical && !horizontal;
        const auto surface =
            forest ? ( ( x + z ) % 2 == 0 ? "orchard" : "meadow" )
                   : ( vertical && horizontal ? "crossroads" : "track" );
        const float yaw = horizontal && !vertical ? quarterTurn : 0.0F;
        m_scenery.ground( surface, center, tile, yaw );
        if ( vertical && horizontal )
          continue;
        if ( forest )
        {
          const bool grove = ( x + 2 * z ) % 5 != 0;
          for ( int i = 0; i < ( grove ? 17 : 6 ); ++i )
          {
            const auto p = center + glm::vec3{ between( -9.45F, 9.45F ), 0,
                                               between( -9.45F, 9.45F ) };
            if ( i % 4 == 0 )
              m_scenery.stone( p, between( -2, 2 ), { .96F, .96F, 1.04F } );
            else
              tree( p );
            verge( p + glm::vec3{ .64F, 0, .4F } );
          }
        }
        else
        {
          // The north and west buildings extend beyond their junction tile.
          const bool besideHouse = road( ( vertical ? z : x ) + 1 );
          for ( const float s : { -1.0F, 1.0F } )
            for ( int i = 0; i < 8; ++i )
            {
              const float along = between( -9.8F, besideHouse ? 3.8F : 9.8F );
              const float offset = s * between( 3.43F, 8.46F );
              const auto p = center + glm::vec3{ vertical ? offset : along, 0,
                                                 vertical ? along : offset };
              if ( i % 3 == 0 && std::abs( offset ) > 5.5F )
                tree( p );
              verge( p );
            }
        }
      }
    }

    auto perimeter() -> void
    {
      // Each visible fence section carries its own collision shape.
      for ( const float s : { -1.0F, 1.0F } )
      {
        for ( int i = 0; i < 100; ++i )
        {
          const float along = 1.5F + 3 * static_cast< float >( i );
          m_scenery.breakable( "split-rail.uv-1m", { along, 0, 150 + s * 149 },
                               0, "rail", { 3, 1.15F, .22F } );
          m_scenery.breakable( "split-rail.uv-1m", { 150 + s * 149, 0, along },
                               quarterTurn, "rail", { 3, 1.15F, .22F } );
        }
      }
    }

    auto farmyard() -> void
    {
      const House farm{ m_scenery,         m_player,  m_viewOffset, m_fadeRoofs,
                        House::Kind::Farm, farmhouse, quarterTurn };
      const auto raven = m_assetManager.loadModel( "raven" );
      for ( int i = 0; i < 5; ++i )
      {
        auto bird = std::make_unique< Raven >( raven, m_player, m_sounds,
                                               farmhouse, i );
        auto& perched = *bird;
        m_scenery.level().add( std::move( bird ) );
        farm.perch( perched, 1.28F * static_cast< float >( i - 2 ) );
      }
      House{ m_scenery,
             m_player,
             m_viewOffset,
             m_fadeRoofs,
             House::Kind::Barn,
             { 153.8F, 0, 140.8F },
             0 };
      m_scenery.fire( { 147.36F, 0, 154.47F } );
      m_scenery.campfire( { 151.7F, 0, 153.43F } );
      m_scenery.mark( "grime", { 151.7F, .25F, 153.43F },
                      { 151.7F, -.1F, 153.43F }, { 2.8F, 2.5F } );
      m_scenery.mark( "grime", { 153.2F, .25F, 149.4F },
                      { 153.2F, -.1F, 149.4F }, { 2.2F, 3.3F } );
      serviceLamp( { 155.7F, 0, 149.54F }, -1.08F, { .045F, .44F, 1.F } );
      serviceLamp( { 150.06F, 0, 145.14F }, .33F, { .05F, .78F, .63F } );
      pine( { 141.26F, 0, 144.15F }, -.74F );
      pine( { 143.78F, 0, 141.1F }, .59F );
      pine( { 137.12F, 0, 148.64F }, 1.7F );
      pine( { 136.78F, 0, 153.18F }, -.24F );
      pine( { 147.83F, 0, 138.76F }, -1.2F );
      pine( { 159.98F, 0, 142.6F }, 1.F );
      for ( const auto& base :
            { glm::vec3{ 144.9F, 0, 146.35F }, glm::vec3{ 148.8F, 0, 144.51F },
              glm::vec3{ 154.87F, 0, 148.94F },
              glm::vec3{ 145.74F, 0, 155.36F } } )
      {
        verge( base );
        verge( base + glm::vec3{ .57F, 0, -.49F } );
        m_scenery.breakable( "thicket", base, .76F, "bramble", {},
                             FragmentKind::Leaves );
      }
      m_scenery.breakable( "wind-pump", { 146.08F, 0, 158.67F }, .95F, "iron",
                           { 1.4F, 4, 1.4F }, FragmentKind::Metal );
      m_scenery.breakable( "pickup", { 156.85F, 0, 147.92F }, 1.06F, {},
                           { 4.24F, 1.55F, 1.86F }, FragmentKind::Metal,
                           -1.10F );
      m_scenery.breakable( "lockbox", { 146.51F, 0, 155.58F }, .51F, {},
                           { .78F, .65F, .6F } );
      m_scenery.breakable( "woodpile", { 145.97F, 0, 147.58F }, quarterTurn,
                           "beam", { 1.28F, .9F, .93F } );
      m_scenery.breakable( "packing-case.uv-1m", { 146.19F, 0, 153.57F }, .39F,
                           "rail", { .84F, .7F, .84F } );
      m_scenery.breakable( "packing-case.uv-1m", { 150.19F, 0, 145.76F }, .2F,
                           "beam", { .84F, .7F, .84F } );
      m_scenery.breakable( "drum", { 150.93F, 0, 145.41F }, -.57F, {},
                           { .64F, .9F, .6F }, FragmentKind::Metal );
      fence( { 154.6F, 0, 153.73F }, 2, -.08F );
      fence( { 153.19F, 0, 155.32F }, 2, -quarterTurn );
      fence( { 146.04F, 0, 144.06F }, 2, quarterTurn );
      tree( { 145.12F, 0, 144.69F } );
      const glm::vec3 roost{ 159.45F, 0, 153.16F };
      m_scenery.tree( "sapling", roost, .71F, { .43F, 2.7F, .42F },
                      "sapling-bark" );
      const auto bat = m_assetManager.loadModel( "bat" );
      for ( int i = 0; i < 4; ++i )
        m_scenery.level().add( std::make_unique< Bat >( bat, roost, i ) );
      m_scenery.stone( { 154.23F, 0, 154.57F }, .64F, { 1, .94F, 1 } );
      for ( const float i : { -4.0F, -2.14F, 2.1F, 3.54F } )
      {
        verge( { 146.39F, 0, 151 + i } );
        verge( { 153.8F + i, 0, 145.33F } );
      }
      for ( const float i : { -3.63F, -2.18F, 2.2F, 3.51F } )
        m_scenery.breakable( "thicket", { 153.8F + i, 0, 145.07F }, .24F,
                             "bramble", {}, FragmentKind::Leaves );
    }

    auto woodlandPatrols() -> void
    {
      const auto worker = m_assetManager.loadModel( "shambler" );
      const Gore gore{ m_scenery.level(), m_assetManager };
      const auto spawn = [ & ]( std::unique_ptr< Shambler > npc ) -> Shambler*
      {
        auto& target = *npc;
        m_scenery.level().add( std::move( npc ) );
        m_scenery.addDestructible( target );
        m_focus.add( target, target.health() );
        return &target;
      };
      const auto patrol = [ & ]( glm::vec3 home, glm::vec3 end,
                                 float pace ) -> void
      {
        spawn( std::make_unique< Shambler >( worker, gore, m_sounds, m_player,
                                             home, end, pace ) );
      };
      // Leave the porch and eastbound road clear. Workers patrol the other
      // approaches.
      patrol( { 149.3F, 0, 163.F }, { 150.6F, 0, 170.F }, 1.F );
      patrol( { 145.7F, 0, 137.6F }, { 149.4F, 0, 134.25F }, .86F );
      patrol( { 159.83F, 0, 163.F }, { 155.1F, 0, 159.F }, 1.09F );
      patrol( { 130.F, 0, 151.5F }, { 124.3F, 0, 149.F }, .94F );
      patrol( { 133.F, 0, 139.55F }, { 138.9F, 0, 134.25F }, .81F );
      patrol( { 165.F, 0, 138.F }, { 160.8F, 0, 142.F }, 1.05F );

      using engine::game::ParticleEmitter;
      auto dust =
          std::make_unique< ParticleEmitter >( ParticleEmitter::Settings{
              .m_texture = m_assetManager.loadTexture( "smoke" ),
              .m_launch = { 0, 1.35F, 0 },
              .m_spread = { 3.5F, .92F, 3.5F },
              .m_acceleration = { 0, -3.3F, 0 },
              .m_startSize = { .34F, .24F },
              .m_endSize = { 1.42F, .75F },
              .m_startColor = { .94F, .65F, .34F, .69F },
              .m_endColor = { .38F, .22F, .11F, 0 },
              .m_lifetime = .61F,
              .m_spin = 3.F } );

      auto sparks =
          std::make_unique< ParticleEmitter >( ParticleEmitter::Settings{
              .m_texture = m_assetManager.loadTexture( "gore-star" ),
              .m_launch = { 0, 2.1F, 0 },
              .m_spread = { 3.8F, 3.2F, 3.8F },
              .m_acceleration = { 0, -16.F, 0 },
              .m_startSize = { .085F, .34F },
              .m_endSize = { .018F, .06F },
              .m_startColor = { 1.F, .95F, .72F, 1.F },
              .m_endColor = { 1.F, .34F, .08F, 0 },
              .m_lifetime = .23F,
              .m_spin = 3.F } );
      // Heel and toe of the sharpened edge in the Cleaver joint's local frame.
      constexpr glm::vec3 heel{ -.316F, -.69F, .589F };
      constexpr glm::vec3 toe{ -.935F, -.603F, 1.768F };
      // The torso and stance block movement. The swinging cleaver does not.
      const ShamblerProfile butcher{
          .m_body = { 1.8F, 5.24F, 1.56F },
          .m_walkStride = 2.08F,
          .m_runStride = 3.6F,
          .m_followRange = 16.F,
          .m_health = 400,
          .m_reward = 500,
          .m_reach = 2.65F,
          .m_spacing = 2.30F,
          .m_push = .51F,
          .m_recoil = .065F,
          .m_attack = { .m_clip = "Chop",
                        .m_joint = "Cleaver",
                        .m_base = heel,
                        .m_tip = toe,
                        .m_radius = .12F,
                        .m_open = .48F,
                        .m_close = .57F,
                        .m_damage = 80 },
          .m_alternate = MeleeAttack{ .m_clip = "Sweep",
                                      .m_joint = "Cleaver",
                                      .m_base = heel,
                                      .m_tip = toe,
                                      .m_radius = .12F,
                                      .m_open = .47F,
                                      .m_close = .66F,
                                      .m_damage = 50 },
          .m_flinch = "Recoil",
          .m_groundImpact = dust.get(),
          .m_guardSparks = sparks.get() };
      m_scenery.level().add( std::move( sparks ) );
      m_scenery.level().add( std::move( dust ) );
      m_boss = spawn( std::make_unique< Shambler >(
          m_assetManager.loadModel( "butcher" ), gore, m_sounds, m_player,
          glm::vec3{ 164.5F, 0, 150.25F }, glm::vec3{ 171.F, 0, 149.25F }, 1.F,
          butcher ) );
    }

    auto hamlets() -> void
    {
      for ( const float x : { 70.0F, 150.0F, 230.0F } )
        for ( const float z : { 70.0F, 150.0F, 230.0F } )
        {
          if ( x == 150 && z == 150 )
            continue;
          const bool garage = x == 150 || ( x == 230 && z == 150 );
          const glm::vec3 c{ x, 0, z };
          House{ m_scenery,
                 m_player,
                 m_viewOffset,
                 m_fadeRoofs,
                 garage ? House::Kind::Station : House::Kind::Cabin,
                 c + glm::vec3{ garage ? -8.45F : -7.35F, 0, 1 },
                 quarterTurn };
          House{ m_scenery,
                 m_player,
                 m_viewOffset,
                 m_fadeRoofs,
                 x < z ? House::Kind::Barn : House::Kind::Farm,
                 c + glm::vec3{ 3.73F, 0, -9 },
                 0 };
          if ( garage )
          {
            serviceLamp( c + glm::vec3{ -3.76F, 0, -2.72F }, .68F,
                         { 1.F, .095F, .045F } );
            m_scenery.breakable( "pickup", c + glm::vec3{ 7.18F, 0, -1.69F },
                                 .18F, {}, { 4.24F, 1.55F, 1.86F },
                                 FragmentKind::Metal, -1.10F );
            for ( const float d : { -1.0F, 0.0F, 1.0F } )
              m_scenery.breakable( "drum", c + glm::vec3{ 5.48F + d, 0, 3.4F },
                                   d, {}, { .64F, .9F, .6F },
                                   FragmentKind::Metal );
            m_scenery.breakable( "packing-case.uv-1m",
                                 c + glm::vec3{ -4.93F, 0, -4.32F }, .33F,
                                 "rail", { .84F, .7F, .84F } );
          }
          else
          {
            m_scenery.breakable( "wind-pump", c + glm::vec3{ -6.75F, 0, 6.45F },
                                 .55F, "iron", { 1.4F, 4, 1.4F },
                                 FragmentKind::Metal );
            fence( c + glm::vec3{ 4.89F, 0, 3.4F }, 2, 0 );
          }
          if ( x < z )
          {
            for ( const float d : { 4.4F, 6.1F, 7.8F } )
              m_scenery.breakable( "woodpile", c + glm::vec3{ d, 0, 5.1F }, 0,
                                   "beam", { 1.28F, .9F, .93F } );
            m_scenery.breakable( "workbench.uv-1m",
                                 c + glm::vec3{ 5.2F, 0, 7.41F }, -.24F, "rail",
                                 { 2.4F, .88F, .83F } );
          }
          else if ( x == z )
          {
            m_scenery.breakable( "truck", c + glm::vec3{ 6.69F, 0, 6.86F },
                                 .48F, {}, { 3.22F, 1.7F, 1.88F },
                                 FragmentKind::Metal, -.785F );
            m_scenery.tree( "snag", c + glm::vec3{ 9.15F, 0, 5.67F }, .71F,
                            { .47F, 2.8F, .47F }, "rail" );
          }
          else
          {
            fence( c + glm::vec3{ 3.44F, 0, 5.33F }, 2, -quarterTurn );
            tree( c + glm::vec3{ 6.5F, 0, 6.4F } );
          }
          m_scenery.fire( c + glm::vec3{ -3.38F, 0, 4.14F } );
          tree( c + glm::vec3{ -5.26F, 0, -5.61F } );
          for ( int i = 0; i < 8; ++i )
            verge( c + glm::vec3{ between( 3.5F, 8.75F ), 0,
                                  between( 3.5F, 8.75F ) } );
        }
    }
  };
}  // namespace chaingore
