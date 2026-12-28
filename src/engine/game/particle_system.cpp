#include "particle_system.h"

#include <algorithm>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/vector_float3.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <random>

#include "engine/game/asset_id.h"
#include "engine/game/decal_emitter.h"
#include "engine/game/level.h"
#include "engine/game/particle_emitter.h"
#include "engine/game/texture.h"

namespace engine::game
{
  auto ParticleSystem::emit( const ParticleEmitter& source, std::size_t count )
      -> void
  {
    const auto& settings = source.settings();
    const auto r = source.rotation();
    const glm::mat3 frame{ glm::eulerAngleYXZ( r.y, r.x, r.z ) };
    std::uniform_real_distribution< float > spread{ -1.F, 1.F };
    count = std::min( count, capacity - m_particles.size() );
    for ( std::size_t i = 0; i < count; ++i )
    {
      const glm::vec3 variation{ spread( m_random ), spread( m_random ),
                                 spread( m_random ) };
      m_particles.push_back(
          { .m_source = &source,
            .m_serial = ++m_serial,
            .m_position = source.position(),
            .m_velocity =
                frame * ( settings.m_launch + variation * settings.m_spread ),
            .m_lifetime =
                settings.m_lifetime * ( 1.F + .22F * spread( m_random ) ),
            .m_scale = 1.F + .36F * spread( m_random ),
            .m_angle = spread( m_random ) * settings.m_angleSpread,
            .m_spin = spread( m_random ) * settings.m_spin } );
    }
  }

  auto ParticleSystem::update( const Level& level, double deltaTime ) -> void
  {
    const auto dt = static_cast< float >( deltaTime );
    std::erase_if(
        m_particles,
        [ & ]( Particle& p ) -> bool
        {
          p.m_age += dt;
          if ( p.m_age >= p.m_lifetime )
            return true;
          const auto& settings = p.m_source->settings();
          const auto next =
              p.m_position +
              ( p.m_velocity + .5F * dt * settings.m_acceleration ) * dt;
          if ( settings.m_onImpact )
            if ( const auto hit = level.traceSegment( p.m_position, next ) )
            {
              settings.m_onImpact->emit( *hit, p.m_scale );
              return true;
            }
          p.m_position = next;
          p.m_velocity += dt * settings.m_acceleration;
          p.m_angle += dt * p.m_spin;
          return false;
        } );
  }

  auto ParticleSystem::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    m_instances.clear();
    for ( const auto& p : m_particles )
    {
      const auto& settings = p.m_source->settings();
      if ( settings.m_inheritVisibility && !p.m_source->isVisible() )
        continue;
      const float t = p.m_age / p.m_lifetime;
      auto color = glm::mix( settings.m_startColor, settings.m_endColor, t );
      if ( settings.m_inheritVisibility )
        color.a *= p.m_source->opacity();
      const Texture* texture = settings.m_texture.get();
      m_instances.push_back(
          { .m_serial = p.m_serial,
            .m_position = p.m_position,
            .m_size = p.m_scale *
                      glm::mix( settings.m_startSize, settings.m_endSize, t ),
            .m_angle = p.m_angle,
            .m_color = color,
            .m_textureId = texture ? texture->id() : AssetId::None } );
    }
    if ( !m_instances.empty() )
    {
      m_batch.setInstances( m_instances );
      m_batch.draw( renderer );
    }
  }
}  // namespace engine::game
