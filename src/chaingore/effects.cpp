#include "effects.h"

#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <random>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/world.h"
#include "level_demo.h"
#include "player.h"
#include "scenery.h"

namespace chaingore
{
  Effects::Effects( engine::game::AssetManagerInterface& assets )
      : m_debris{ assets },
        m_souls{ assets },
        m_drop{ assets.loadTexture( "droplet" ) },
        m_clot{ assets.loadTexture( "clot" ) },
        m_pool{ assets.loadTexture( "blood-pool" ) },
        m_smear{ assets.loadTexture( "spatter" ) },
        m_flame{ assets.loadTexture( "flame" ) },
        m_smoke{ assets.loadTexture( "smoke" ) },
        m_star{ assets.loadTexture( "gore-star" ) },
        m_heart{ assets.loadTexture( "gore-heart" ) },
        m_glint{ assets.loadTexture( "loot-glint" ) }
  {
  }

  auto Effects::random() -> float
  {
    return std::generate_canonical< float, 24 >( m_random );
  }

  auto Effects::stain( glm::vec3 position, float diameter ) -> void
  {
    // The paths and floors in this district share the same ground plane.
    const auto pi = std::numbers::pi_v< float >;
    auto& decal = m_marks.emplace_back( engine::game::Decal::Style{
        .m_texture = diameter > 1.F ? m_pool : m_smear,
        .m_size = { diameter, diameter },
        .m_color = { .56F, .035F, .025F, .92F },
        .m_lifetime = 32.F,
        .m_fade = 4.F } );
    decal.setPosition( { position.x, .013F, position.z } );
    decal.setRotation( { -.5F * pi, random() * 2.F * pi, 0 } );
  }

  auto Effects::emit( Instance sprite, glm::vec3 velocity, float gravity,
                      float life ) -> void
  {
    sprite.m_serial = ++m_serial;
    m_particles.push_back( { .m_start = sprite,
                             .m_velocity = velocity,
                             .m_gravity = gravity,
                             .m_life = life } );
  }

  auto Effects::burst( const Cue& cue ) -> void
  {
    const auto effect = cue.m_effect;
    if ( effect == Effect::GroundImpact )
    {
      for ( int i = 0; i < 18; ++i )
      {
        const auto angle = 2.F * std::numbers::pi_v< float > * random();
        const auto speed = .7F + 2.2F * random();
        const auto size = .32F + .48F * random();
        emit( { .m_serial = 0,
                .m_position = cue.m_position,
                .m_size = { size, size },
                .m_angle = angle,
                .m_color = { .64F, .53F, .38F, .52F },
                .m_textureId = m_smoke->id() },
              { std::cos( angle ) * speed, .5F + random(),
                std::sin( angle ) * speed },
              1.6F, .38F + .44F * random() );
      }
      return;
    }
    const bool blood = effect == Effect::Kill || effect == Effect::Wound ||
                       effect == Effect::Flesh;
    const bool spark = effect == Effect::Block || effect == Effect::Impact ||
                       effect == Effect::Metal;
    const bool leaves = effect == Effect::Leaves;
    const bool glass = effect == Effect::Glass;
    const bool heavy = effect == Effect::Kill || effect == Effect::Crash;
    if ( blood )
      stain( cue.m_position, heavy ? 1.8F : .83F );
    const auto color = blood    ? glm::vec4{ .81F, .025F, .013F, 1 }
                       : leaves ? glm::vec4{ .54F, .56F, .15F, 1.F }
                       : spark  ? glm::vec4{ 1, .8F, .23F, 1 }
                       : glass  ? glm::vec4{ .55F, .86F, 1, 1 }
                                : glm::vec4{ .75F, .42F, .18F, 1 };
    for ( int i = 0; i < ( heavy ? 42 : 16 ); ++i )
    {
      const auto& texture = blood ? ( ( i % 3 ) == 0 ? m_clot : m_drop )
                            : spark || glass ? m_star
                                             : m_clot;
      const auto w = ( .04F + .11F * random() ) * ( heavy ? 1.6F : 1.F );
      const auto speed = heavy ? 6.F : 3.F;
      const glm::vec3 velocity{ ( random() - .5F ) * speed, random() * speed,
                                ( random() - .5F ) * speed };
      emit( { .m_serial = 0,
              .m_position = cue.m_position,
              .m_size = { w, w * 1.35F },
              .m_angle = random() * 6.F,
              .m_color = color,
              .m_textureId = texture->id() },
            velocity, 9.81F, .23F + .63F * random() );
    }
  }

  auto Effects::fire( glm::vec3 position, bool chimney ) -> void
  {
    const auto side = random() - .5F;
    if ( random() < .41F )
    {
      const auto start = position + glm::vec3{ 0, chimney ? 0.F : .86F, 0 };
      emit( { .m_serial = 0,
              .m_position = start,
              .m_size = { .44F, .50F },
              .m_angle = 6.F * random(),
              .m_color = { .38F, .34F, .31F, .31F },
              .m_textureId = m_smoke->id() },
            { -.14F + .36F * side, .92F + .52F * random(),
              .22F - .26F * random() },
            .12F, 3.4F );
    }
    if ( chimney )
      return;
    const auto size = .35F + .6F * random();
    position += glm::vec3{ side * .47F, 0, ( random() - .5F ) * .4F };
    emit( { .m_serial = 0,
            .m_position = position,
            .m_size = { size, size * 1.52F },
            .m_angle = side * .45F,
            .m_color = { 1, .84F, .55F, .83F },
            .m_textureId = m_flame->id() },
          { side * .35F, 1.3F, 0 }, 0, .47F );
  }

  auto Effects::update( const DemoLevel& game, float dt ) -> void
  {
    m_debris.update( dt, game.feedback() );
    m_souls.update( game.feedback(), game.position() + glm::vec3{ 0, .32F, 0 },
                    dt );
    m_time += dt;
    for ( auto& mark : m_marks ) mark.update( static_cast< double >( dt ) );
    while ( !m_marks.empty() && m_marks.front().expired() ) m_marks.pop_front();
    for ( auto& particle : m_particles ) particle.m_age += dt;
    std::erase_if( m_particles,
                   []( const Particle& p ) -> bool
                   {
                     return p.m_age >= p.m_life;
                   } );
    for ( const auto& cue : game.feedback() )
      if ( cue.m_effect != Effect::Ravens && cue.m_effect != Effect::PickUp &&
           cue.m_effect != Effect::Swing && cue.m_effect != Effect::Recover &&
           cue.m_effect != Effect::Rewarded &&
           cue.m_effect != Effect::Splinter )
        burst( cue );
    m_clock += dt;
    while ( m_clock >= .046F )
    {
      for ( const auto& source : game.fires() )
      {
        if ( glm::distance( source.m_source, game.position() ) >= 42.F )
          continue;
        const auto& support =
            game.world().activeLevel().state( source.m_support ).m_appearance;
        if ( support.m_visible && support.m_opacity > 0.F )
          fire( source.m_source, source.m_chimney );
      }
      if ( !game.player().m_hasSaw && random() < .78F )
        emit( { .m_serial = 0,
                .m_position = sawPosition + glm::vec3{ 0, .11F, 0 },
                .m_size = { .21F, .22F },
                .m_angle = random(),
                .m_color = glm::vec4{ 1 },
                .m_textureId = m_glint->id() },
              { random() - .5F, .3F + .5F * random(), random() - .5F }, 0,
              1.1F );
      m_clock -= .046F;
    }
    m_visible.clear();
    if ( const auto lost = game.remains() )
      m_visible.push_back(
          { .m_serial = 0,
            .m_position = *lost + glm::vec3{ 0, .54F, 0 },
            .m_size = { 1.66F, 2.2F + .18F * std::sin( m_time * 5.F ) },
            .m_angle = 0,
            .m_color = glm::vec4{ 1 },
            .m_textureId = m_heart->id() } );
    if ( !game.player().m_hasSaw )
    {
      m_visible.push_back(
          { .m_serial = 1,
            .m_position = sawPosition + glm::vec3{ 0, .43F, 0 },
            .m_size = { .85F, 1.64F + .14F * std::sin( m_time * 8.F ) },
            .m_angle = 0,
            .m_color = glm::vec4{ 1 },
            .m_textureId = m_glint->id() } );
    }
    // Preserve serial ordering for the renderer's interpolation pass.
    for ( const auto& p : m_particles )
    {
      auto sprite = p.m_start;
      const auto t = p.m_age;
      const auto u = t / p.m_life;
      if ( sprite.m_textureId == m_glint->id() )
      {
        if ( game.player().m_hasSaw )
          continue;
        sprite.m_size *= 1.F - .68F * u;
      }
      sprite.m_position += p.m_velocity * t;
      sprite.m_position.y -= .5F * p.m_gravity * t * t;
      if ( sprite.m_position.y < 0.F )
        continue;
      sprite.m_color.a *= 1.F - u * u;
      if ( sprite.m_textureId == m_smoke->id() )
      {
        sprite.m_angle += t * 1.2F;
        sprite.m_size *= 1.F + u * 3.2F;
        sprite.m_position += glm::vec3{ -.115F, 0, .075F } * t * t;
      }
      else
        sprite.m_angle += t * ( p.m_gravity > 0.F ? 6.F : .21F );
      if ( sprite.m_textureId == m_flame->id() )
        sprite.m_size *= 1.F - u * .7F;
      m_visible.push_back( sprite );
    }
    m_batch.setInstances( m_visible );
  }

  auto Effects::draw( engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    for ( const auto& decal : m_marks ) renderer.pushDecal( &decal );
    m_debris.draw( renderer );
    m_souls.draw( renderer );
    renderer.pushParticleBatch( &m_batch );
  }
}  // namespace chaingore
