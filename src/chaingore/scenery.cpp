#include "scenery.h"

#include <cmath>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>
#include <utility>

#include "chaingore/debris.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/decal.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/particle_emitter.h"

namespace chaingore
{
  using engine::game::ParticleEmitter;

  auto Scenery::mark( std::string_view texture, glm::vec3 from, glm::vec3 to,
                      glm::vec2 size ) -> void
  {
    const auto hit = m_level.traceSegment( from, to );
    if ( !hit || !hit->m_receivesDecals )
      return;
    auto decal =
        std::make_unique< engine::game::Decal >( engine::game::Decal::Style{
            .m_texture = m_assetManager.loadTexture( texture ),
            .m_size = size } );
    decal->project( *hit );
    decal->setUpdatePolicy( engine::game::UpdatePolicy::Never );
    m_level.add( std::move( decal ) );
  }

  auto Scenery::attachEmitter( engine::game::Entity& parent, glm::vec3 source,
                               ParticleEmitter::Settings settings ) -> void
  {
    settings.m_inheritVisibility = true;
    auto item = std::make_unique< ParticleEmitter >( std::move( settings ) );
    item->setPosition( source );
    auto& emitter = *item;
    m_level.add( std::move( item ) );
    parent.attachChild( emitter );
  }

  auto Scenery::smoke( engine::game::Entity& parent, glm::vec3 source ) -> void
  {
    attachEmitter( parent, source,
                   { .m_texture = m_assetManager.loadTexture( "smoke" ),
                     .m_launch = { -.14F, 1.18F, .09F },
                     .m_spread = { .18F, .26F, .13F },
                     .m_acceleration = { -.23F, -.12F, .15F },
                     .m_startSize = { .44F, .5F },
                     .m_endSize = { 1.82F, 2.12F },
                     .m_startColor = { .38F, .34F, .31F, .31F },
                     .m_endColor = { .63F, .65F, .68F, 0 },
                     .m_lifetime = 3.4F,
                     .m_spin = 1.2F,
                     .m_rate = 9 } );
  }

  auto Scenery::addFirelightAndSmoke( engine::game::Entity& parent,
                                      glm::vec3 source ) -> void
  {
    smoke( parent, source + glm::vec3{ 0, .86F, 0 } );

    auto glow = std::make_unique< Firelight >();
    glow->setColor( { 1, .32F, .085F } );
    glow->setPosition( source + glm::vec3{ 0, .4F, 0 } );
    glow->setRadius( 4.75F );
    glow->setConsidersLightBlocking( false );
    auto& flicker = *glow;
    m_level.add( std::move( glow ) );
    parent.attachChild( flicker );
  }

  auto Scenery::fire( glm::vec3 base ) -> void
  {
    auto& barrel = breakable( "drum", base, 0.0F, {}, { .64F, .94F, .61F },
                              FragmentKind::Metal );
    auto& coals = prop( "ember-bed", base + glm::vec3{ 0, .924F, 0 } );
    coals.setCastsShadow( false );
    barrel.attachChild( coals );

    // Feed the perimeter at slightly different rates. The flames converge
    // above the coals and share a single light and plume.
    const auto source = base + glm::vec3{ 0, 1.035F, 0 };
    const auto flame = m_assetManager.loadTexture( "flame" );
    for ( int i = 0; i < 4; ++i )
    {
      const auto angle = static_cast< float >( i ) * quarterTurn;
      const glm::vec3 radial{ std::cos( angle ), 0, std::sin( angle ) };
      attachEmitter( barrel, source + .128F * radial,
                     { .m_texture = flame,
                       .m_launch = glm::vec3{ 0, .88F, 0 } - .19F * radial,
                       .m_spread = { .22F, .34F, .22F },
                       .m_acceleration = { .12F, .22F, 0 },
                       .m_startSize = { .335F, .49F },
                       .m_endSize = { .105F, .42F },
                       .m_startColor = { 1.3F, 1.2F, .92F, 1 },
                       .m_endColor = { 1.1F, .21F, .02F, 0 },
                       .m_lifetime = .86F,
                       .m_angleSpread = .16F,
                       .m_spin = .26F,
                       .m_rate = 5.F + static_cast< float >( i ) } );
    }
    addFirelightAndSmoke( barrel, source );
  }

  auto Scenery::campfire( glm::vec3 base ) -> void
  {
    auto& hearth = prop( "campfire", base );
    const auto source = base + glm::vec3{ 0, .31F, 0 };
    attachEmitter( hearth, source,
                   { .m_texture = m_assetManager.loadTexture( "flame" ),
                     .m_launch = { 0, 1.41F, 0 },
                     .m_spread = { .59F, .58F, .59F },
                     .m_acceleration = { .17F, .8F, 0 },
                     .m_startSize = { .52F, .89F },
                     .m_endSize = { .16F, .39F },
                     .m_startColor = { 1.F, 1.F, .74F, 1 },
                     .m_endColor = { 1.F, .16F, .04F, 0 },
                     .m_lifetime = .65F,
                     .m_angleSpread = .32F,
                     .m_spin = .52F,
                     .m_rate = 55 } );
    addFirelightAndSmoke( hearth, source );
  }
}  // namespace chaingore
