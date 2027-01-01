#include "particle_system.h"

#include <algorithm>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <random>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/decal_emitter.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/particle_emitter.h"
#include "engine/game/texture.h"
#include "engine/game/trigger_message.h"
#include "physics.h"
#include "surface_cache.h"

namespace engine::game
{
  auto ParticleSystem::emit(
      const std::shared_ptr< const ParticleEmitter::Settings >& settings,
      const TransformState& source, std::size_t count, EntityId owner ) -> void
  {
    std::uniform_real_distribution< float > spread{ -1.F, 1.F };
    count = std::min( count, capacity - m_particles.size() );
    for ( std::size_t i = 0; i < count; ++i )
    {
      const glm::vec3 variation{ spread( m_random ), spread( m_random ),
                                 spread( m_random ) };
      m_particles.push_back(
          { .m_settings = settings,
            .m_owner = owner,
            .m_serial = ++m_serial,
            .m_position =
                source.m_position +
                source.m_rotation *
                    ( settings->m_positionSpread *
                      glm::vec3{ spread( m_random ), spread( m_random ),
                                 spread( m_random ) } ),
            .m_velocity =
                source.m_rotation *
                ( settings->m_launch + variation * settings->m_spread ),
            .m_lifetime =
                settings->m_lifetime * ( 1.F + .22F * spread( m_random ) ),
            .m_scale = 1.F + .36F * spread( m_random ),
            .m_angle = spread( m_random ) * settings->m_angleSpread,
            .m_spin = spread( m_random ) * settings->m_spin } );
    }
  }

  auto ParticleSystem::emitModel( ParticleEmitter::ModelParticle particle )
      -> void
  {
    const Model& model = *particle.m_model;
    const auto size =
        glm::abs( particle.m_transform.m_scale ) * model.naturalDimensions();
    const float radius = .5F * std::min( { size.x, size.y, size.z } );
    const auto previous = particle.m_transform;
    const auto appearance = particle.m_appearance;
    m_models.push_back( { .m_particle = std::move( particle ),
                          .m_previous = previous,
                          .m_previousAppearance = appearance,
                          .m_opacity = appearance.m_opacity,
                          .m_radius = radius } );
  }

  auto ParticleSystem::update( Level& level, double deltaTime ) -> void
  {
    const auto dt = static_cast< float >( deltaTime );
    SurfaceCache surfaces;
    std::erase_if(
        m_models,
        [ & ]( ModelInstance& instance ) -> bool
        {
          auto& p = instance.m_particle;
          p.m_lifetime -= dt;
          if ( p.m_lifetime <= 0.F )
            return true;
          instance.m_previous = p.m_transform;
          instance.m_previousAppearance.m_opacity = p.m_appearance.m_opacity;
          if ( p.m_lifetime < p.m_fade )
            p.m_appearance.m_opacity =
                instance.m_opacity * p.m_lifetime / p.m_fade;
          if ( instance.m_resting )
            return false;

          Physics::advance( p.m_transform, p.m_velocity, p.m_spin,
                            level.gravity(), dt );
          auto& next = p.m_transform.m_position;
          if ( const auto hit = level.traceSegment(
                   instance.m_previous.m_position, next, {}, surfaces ) )
          {
            const auto normal = hit->m_normal;
            next = hit->m_point + normal * instance.m_radius;
            const float incoming =
                std::min( 0.F, glm::dot( p.m_velocity, normal ) );
            const auto tangent = p.m_velocity - incoming * normal;
            p.m_velocity = p.m_tangentRetention * tangent -
                           p.m_restitution * incoming * normal;
            p.m_spin *= p.m_tangentRetention;
            instance.m_resting = glm::dot( level.gravity(), normal ) < 0.F &&
                                 glm::dot( p.m_velocity, p.m_velocity ) <=
                                     p.m_restSpeed * p.m_restSpeed;
          }
          return false;
        } );
    std::erase_if( m_particles,
                   [ & ]( Particle& p ) -> bool
                   {
                     p.m_age += dt;
                     if ( p.m_age >= p.m_lifetime )
                       return true;
                     const auto& settings = *p.m_settings;
                     const auto next =
                         p.m_position +
                         ( p.m_velocity + .5F * dt * settings.m_acceleration ) *
                             dt;
                     if ( settings.m_onImpact )
                       if ( const auto hit = level.traceSegment(
                                p.m_position, next, p.m_owner, surfaces ) )
                       {
                         settings.m_onImpact->emit( level, *hit, p.m_scale );
                         return true;
                       }
                     p.m_position = next;
                     p.m_velocity += dt * settings.m_acceleration;
                     p.m_angle += dt * p.m_spin;
                     return false;
                   } );
  }

  auto ParticleSystem::draw( const Level& level, DrawInterface& renderer ) const
      -> void
  {
    static const GeometryState geometry;
    for ( const auto& instance : m_models )
    {
      const auto& p = instance.m_particle;
      renderer.pushModel(
          *p.m_model,
          { .m_previous = { .m_transform = instance.m_previous,
                            .m_appearance = instance.m_previousAppearance,
                            .m_geometry = geometry,
                            .m_bones = {} },
            .m_current = { .m_transform = p.m_transform,
                           .m_appearance = p.m_appearance,
                           .m_geometry = geometry,
                           .m_bones = {} } } );
    }
    m_instances.clear();
    for ( const auto& p : m_particles )
    {
      const auto& settings = *p.m_settings;
      const float t = p.m_age / p.m_lifetime;
      auto color = glm::mix( settings.m_startColor, settings.m_endColor, t );
      if ( settings.m_inheritVisibility && p.m_owner )
      {
        const auto& appearance = level.state( p.m_owner ).m_appearance;
        if ( !appearance.m_visible || appearance.m_opacity <= 0.F )
          continue;
        color.a *= appearance.m_opacity;
      }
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
