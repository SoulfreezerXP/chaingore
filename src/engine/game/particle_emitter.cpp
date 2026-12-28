#include "engine/game/particle_emitter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "engine/game/decal_emitter.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "particle_system.h"

namespace engine::game
{
  ParticleEmitter::ParticleEmitter( Settings settings )
      : m_settings{ std::move( settings ) }
  {
    if ( !std::isfinite( m_settings.m_rate ) || m_settings.m_rate < 0 ||
         !std::isfinite( m_settings.m_lifetime ) || m_settings.m_lifetime <= 0 )
      throw std::invalid_argument( "Invalid particle rate or lifetime" );
    if ( m_settings.m_rate == 0 )
      setUpdatePolicy( UpdatePolicy::Never );
  }

  auto ParticleEmitter::settings() const -> const Settings&
  {
    return m_settings;
  }

  auto ParticleEmitter::emit( std::size_t count ) const -> void
  {
    if ( m_settings.m_onImpact && !sharesLevel( *m_settings.m_onImpact ) )
      throw std::invalid_argument(
          "Impact emitter must belong to the same level" );
    level().m_particleSystem->emit( *this, count );
  }

  auto ParticleEmitter::update( double deltaTime ) -> void
  {
    if ( !isVisible() || deltaTime <= 0 )
      return;
    m_remainder += deltaTime * static_cast< double >( m_settings.m_rate );
    if ( m_remainder >= 1.0 )
    {
      const auto count = std::floor( m_remainder );
      m_remainder -= count;
      emit( static_cast< std::size_t >( std::min(
          count, static_cast< double >( ParticleSystem::capacity ) ) ) );
    }
  }

  auto ParticleEmitter::draw( RenderSubmissionInterface& ) const -> void
  {
    // All particles are submitted by the level, including detached bursts.
  }
}  // namespace engine::game
