#include "chaingore/gore_balance.h"

#include <algorithm>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/particle_emitter.h"

namespace chaingore
{
  auto GoreBalance::credit( GoreGain gain ) -> void
  {
    gain.m_amount = std::min(
        gain.m_amount, std::numeric_limits< std::uint32_t >::max() - m_total );
    if ( !gain.m_amount )
      return;
    m_gains.push_back( gain );
    m_total += gain.m_amount;
  }

  auto GoreBalance::drop( glm::vec3 point ) -> std::optional< GoreGain >
  {
    m_gains.clear();
    if ( !m_total )
      return {};
    return GoreGain{ .m_amount = std::exchange( m_total, 0U ),
                     .m_origin = point,
                     .m_recovered = true };
  }

  auto GoreRecovery::leave( GoreBalance& balance, glm::vec3 position ) -> void
  {
    m_beacon = nullptr;
    m_lost = balance.drop( position );
  }

  auto GoreRecovery::spawn( engine::game::Level& level,
                            engine::game::AssetManagerInterface& assets )
      -> void
  {
    if ( !m_lost )
      return;
    using engine::game::ParticleEmitter;
    const auto center = m_lost->m_origin;
    auto heart = std::make_unique< ParticleEmitter >( ParticleEmitter::Settings{
        .m_texture = assets.loadTexture( "gore-heart" ),
        .m_launch = { 0, .34F, 0 },
        .m_startSize = { 1.83F, 2.15F },
        .m_endSize = { 1.48F, 2.53F },
        .m_lifetime = .76F,
        .m_angleSpread = .24F,
        .m_spin = .21F,
        .m_rate = 7,
        .m_inheritVisibility = true } );
    heart->setPosition( center );
    m_beacon = heart.get();
    level.add( std::move( heart ) );

    auto vapour =
        std::make_unique< ParticleEmitter >( ParticleEmitter::Settings{
            .m_texture = assets.loadTexture( "gore-wisp" ),
            .m_launch = { 0, 1.1F, 0 },
            .m_spread = { .61F, .53F, .61F },
            .m_acceleration = { 0, -.45F, 0 },
            .m_startSize = { .76F, .67F },
            .m_endSize = { .28F, .4F },
            .m_endColor = { .4F, .15F, .4F, 0 },
            .m_lifetime = 1.48F,
            .m_spin = 2.8F,
            .m_rate = 28.F,
            .m_inheritVisibility = true } );
    vapour->setPosition( center - glm::vec3{ 0, .68F, 0 } );
    auto& motes = *vapour;
    level.add( std::move( vapour ) );
    m_beacon->attachChild( motes );

    auto light = std::make_unique< engine::game::Light >();
    light->setPosition( center - glm::vec3{ 0, .47F, 0 } );
    light->setColor( { 1, .017F, .025F } );
    light->setIntensity( 2.3F );
    light->setRadius( 2.4F );
    light->setUpdatePolicy( engine::game::UpdatePolicy::Never );
    auto& glow = *light;
    level.add( std::move( light ) );
    m_beacon->attachChild( glow );
  }

  auto GoreRecovery::inReach( const engine::game::Entity& player,
                              const engine::game::Level& level ) const -> bool
  {
    if ( !m_beacon ||
         glm::distance( player.position(), m_beacon->position() ) > 1.24F )
      return false;
    const auto hit =
        level.traceSegment( player.position(), m_beacon->position(), &player );
    return !hit || hit->m_entity == &player;
  }

  auto GoreRecovery::collect( GoreBalance& balance,
                              const engine::game::Entity& player,
                              const engine::game::Level& level ) -> bool
  {
    if ( !m_lost || !inReach( player, level ) )
      return false;
    balance.credit( *m_lost );
    m_beacon->setVisible( false );
    m_beacon = nullptr;
    m_lost.reset();
    return true;
  }
}  // namespace chaingore
