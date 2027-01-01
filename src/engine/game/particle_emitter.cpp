#include "engine/game/particle_emitter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/trigger_message.h"
#include "particle_system.h"

namespace engine::game
{
  ParticleEmitter::ParticleEmitter( Settings settings )
      : m_settings{
            std::make_shared< const Settings >( std::move( settings ) ) }
  {
    if ( !std::isfinite( m_settings->m_rate ) || m_settings->m_rate < 0 ||
         !std::isfinite( m_settings->m_lifetime ) ||
         m_settings->m_lifetime <= 0 )
      throw std::invalid_argument( "Invalid particle rate or lifetime" );
  }

  auto ParticleEmitter::emitModel( Level& level, ModelParticle particle )
      -> void
  {
    if ( !particle.m_model ||
         !( particle.m_lifetime > 0.F && std::isfinite( particle.m_lifetime ) &&
            particle.m_fade >= 0.F && particle.m_fade <= particle.m_lifetime &&
            particle.m_restitution >= 0.F && particle.m_restitution <= 1.F &&
            particle.m_tangentRetention >= 0.F &&
            particle.m_tangentRetention <= 1.F &&
            particle.m_restSpeed >= 0.F ) )
      throw std::invalid_argument( "Invalid model particle" );
    level.m_particleSystem->emitModel( std::move( particle ) );
  }

  auto ParticleEmitter::emit( Level& level, const TransformState& source,
                              std::size_t count, EntityId owner ) const -> void
  {
    if ( owner && m_settings->m_inheritVisibility )
    {
      const auto& appearance = level.state( owner ).m_appearance;
      if ( !appearance.m_visible || appearance.m_opacity <= 0.F )
        return;
    }
    level.m_particleSystem->emit( m_settings, source, count, owner );
  }

  auto ParticleEmitter::update( Level& level, const TransformState& source,
                                double dt, EntityId owner ) -> void
  {
    if ( !( dt > 0 ) )
      return;
    m_remainder += dt * static_cast< double >( m_settings->m_rate );
    if ( m_remainder < 1. )
      return;
    const auto count = std::floor( m_remainder );
    m_remainder -= count;
    emit( level, source,
          static_cast< std::size_t >( std::min(
              count, static_cast< double >( ParticleSystem::capacity ) ) ),
          owner );
  }
}  // namespace engine::game
