#include "gore.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <utility>

#include "chaingore/debris.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/decal.h"
#include "engine/game/decal_emitter.h"
#include "engine/game/level.h"
#include "engine/game/particle_emitter.h"

namespace chaingore
{
  namespace
  {
    using engine::game::Decal;
    using engine::game::DecalEmitter;
    using engine::game::ParticleEmitter;

    auto stain( engine::game::Level& level, Decal::Style style )
        -> DecalEmitter&
    {
      auto source = std::make_unique< DecalEmitter >( std::move( style ) );
      auto& result = *source;
      level.add( std::move( source ) );
      return result;
    }

    auto spray( engine::game::Level& level, ParticleEmitter::Settings settings )
        -> ParticleEmitter&
    {
      auto source =
          std::make_unique< ParticleEmitter >( std::move( settings ) );
      auto& result = *source;
      level.add( std::move( source ) );
      return result;
    }
  }  // namespace

  Gore::Gore( engine::game::Level& level,
              engine::game::AssetManagerInterface& assets )
      : m_canvas{ assets.loadModel( "torn-canvas" ) },
        m_tissue{ assets.loadModel( "gore-fragment" ) },
        m_bone{ assets.loadModel( "marrow-chip" ) },
        m_offal{ assets.loadModel( "offal" ) },
        m_blood{ spray(
            level, { .m_texture = assets.loadTexture( "droplet" ),
                     .m_launch = { 0, 1.9F, 4.65F },
                     .m_spread = { 3.5F, 4.6F, 5.65F },
                     .m_acceleration = { 0, -14.F, 0 },
                     .m_startSize = { .115F, .255F },
                     .m_endSize = { .05F, .093F },
                     .m_startColor = { 1.F, .058F, .061F, 1 },
                     .m_endColor = { .34F, .012F, .006F, .88F },
                     .m_lifetime = 1.55F,
                     .m_spin = 9.F,
                     .m_onImpact = &stain(
                         level, { .m_texture = assets.loadTexture( "spatter" ),
                                  .m_size = { .48F, .59F },
                                  .m_color = { .54F, .026F, .045F, .94F },
                                  .m_lifetime = 180,
                                  .m_fade = 12 } ) } ) },
        m_clots{ spray(
            level,
            { .m_texture = assets.loadTexture( "clot" ),
              .m_launch = { 0, 2.F, 1.7F },
              .m_spread = { 2.67F, 3.4F, 3.25F },
              .m_acceleration = { 0, -14.F, 0 },
              .m_startSize = { .32F, .47F },
              .m_endSize = { .2F, .31F },
              .m_startColor = { .98F, .065F, .059F, 1 },
              .m_endColor = { .5F, .02F, .024F, 1 },
              .m_lifetime = 1.32F,
              .m_spin = 14.F,
              .m_onImpact = &stain(
                  level, { .m_texture = assets.loadTexture( "blood-pool" ),
                           .m_size = { .55F, .76F },
                           .m_color = { .56F, .031F, .043F, .96F },
                           .m_lifetime = 180,
                           .m_fade = 12 } ) } ) },
        m_mist{ spray( level, { .m_texture = assets.loadTexture( "smoke" ),
                                .m_launch = { 0, .45F, 2.3F },
                                .m_spread = { 2.5F, 2.7F, 3.1F },
                                .m_acceleration = { 0, -3.F, 0 },
                                .m_startSize = { .45F, .48F },
                                .m_endSize = { 1.34F, 1.17F },
                                .m_startColor = { .82F, .018F, .039F, .76F },
                                .m_endColor = { .27F, .013F, .028F, 0 },
                                .m_lifetime = .51F,
                                .m_spin = 2.F } ) },
        m_pool{ stain( level, { .m_texture = assets.loadTexture( "blood-pool" ),
                                .m_size = { 1.55F, 1.94F },
                                .m_color = { .48F, .02F, .028F, .94F },
                                .m_lifetime = 180,
                                .m_fade = 12 } ) }
  {
    m_pool.setRotation( { std::numbers::pi_v< float > * .5F, 0, 0 } );
  }

  auto Gore::burst( glm::vec3 point, glm::vec3 forward, glm::vec3 bladeTravel,
                    Debris& debris ) const -> void
  {
    forward.y = 0;
    bladeTravel.y = 0;
    forward = glm::length( forward ) > .001F ? glm::normalize( forward )
                                             : glm::vec3{ 0, 0, 1 };
    if ( glm::length( bladeTravel ) > .001F )
      forward =
          glm::normalize( forward + .83F * glm::normalize( bladeTravel ) );

    const float yaw = std::atan2( forward.x, forward.z );
    for ( auto* source : { &m_blood, &m_mist, &m_clots } )
    {
      source->setPosition( point );
      source->setRotation( { 0, yaw, 0 } );
    }
    m_blood.emit( 96 );
    m_mist.emit( 28 );
    m_clots.emit( 27 );
    int i = 0;
    const auto scatter = [ & ]( const auto& fragment, int count, float speed,
                                float lifetime ) -> void
    {
      for ( int j = 0; j < count; ++j, ++i )
      {
        const auto angle = static_cast< float >( i ) * 2.4F + yaw;
        const float c = std::cos( angle ), s = std::sin( angle );
        const auto velocity =
            speed *
            ( forward + glm::vec3{ c * 1.42F,
                                   .62F + static_cast< float >( i % 5 ) * .45F,
                                   s * 1.42F } );
        debris.launch( fragment, point, velocity, { 13.F * s, 16.F * c, 12 },
                       .025F, { angle, 0, angle }, {},
                       { .m_lifetime = lifetime, .m_trace = true } );
      }
    };
    scatter( m_canvas, 7, 1.84F, 1.58F );
    scatter( m_tissue, 18, 2.2F, 4.7F );
    scatter( m_bone, 9, 2.76F, 6.F );
    scatter( m_offal, 4, 1.36F, 6.F );
  }

  auto Gore::cut( glm::vec3 point, glm::vec3 towardAttacker, int damage ) const
      -> void
  {
    // Split the spray across the visible side of the cut. A single forward
    // plume disappears into large targets. Keep the burst bounded per hit.
    const auto force = static_cast< std::size_t >( std::clamp( damage, 0, 80 ) );
    const float yaw = std::atan2( towardAttacker.x, towardAttacker.z );
    for ( const auto side : { -1.F, 1.F } )
    {
      for ( auto* source : { &m_blood, &m_mist, &m_clots } )
      {
        source->setPosition( point );
        source->setRotation( { -.18F, yaw + side * .97F, 0 } );
      }
      m_blood.emit( 10 + force / 3 );
      m_mist.emit( 3 + force / 12 );
      m_clots.emit( 1 + force / 16 );
    }
  }

  auto Gore::wound( glm::vec3 point, glm::vec3 forward ) const -> void
  {
    for ( auto* emitter : { &m_blood, &m_mist } )
    {
      emitter->setPosition( point );
      emitter->setRotation( { 0, std::atan2( forward.x, forward.z ), 0 } );
    }
    m_blood.emit( 18 );
    m_mist.emit( 5 );
  }

  auto Gore::bleed( glm::vec3 point ) const -> void
  {
    m_pool.setPosition( point );
    m_pool.emit( 1.8F );
    m_clots.setPosition( point );
    m_clots.setRotation( { .88F, 0, 0 } );
    m_clots.emit( 12 );
  }
}  // namespace chaingore
