#include "soul_flow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <numbers>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/render_submission_interface.h"

namespace chaingore
{
  namespace
  {
    constexpr std::uint64_t strands = 7, samples = 10;
    constexpr float arrival = .90F;
  }  // namespace

  SoulFlow::SoulFlow( engine::game::AssetManagerInterface& assets )
      : m_wisp{ assets.loadTexture( "gore-wisp" ) }
  {
  }

  auto SoulFlow::trace( const Trail& trail, glm::vec3 chest ) -> void
  {
    // Each point follows its strand's head with a short time offset. A
    // stable serial keeps interpolation on the same point as the tail grows.
    const auto& cue = trail.m_gain;
    for ( unsigned i = 0; i < strands; ++i )
    {
      const auto phase = static_cast< float >( i ) * 2.39996F;
      const auto age = trail.m_age - .12F - .031F * static_cast< float >( i );
      for ( unsigned j = 0; j < samples; ++j )
      {
        const auto tail = static_cast< float >( j ) / samples;
        const auto t = ( age - .24F * tail ) / .78F;
        if ( t <= 0.F || t >= 1.F )
          continue;
        const float envelope = std::sin( std::numbers::pi_v< float > * t );
        const float theta = phase + t * 3.1F;
        const auto orbit =
            glm::vec3{ std::cos( theta ), .88F + .47F * std::sin( phase ),
                       std::sin( theta ) };
        const auto pos =
            glm::mix( cue.m_position, chest, t * t ) +
            orbit * envelope *
                ( cue.m_effect == Effect::Recover ? 1.26F : 1.03F );
        const float size = ( .32F + .38F * envelope ) * ( 1.F - .53F * tail );
        const float alpha = std::min( 5.F * envelope, 1.F ) * ( 1.F - tail );
        m_points.push_back(
            { .m_serial = trail.m_base + i * samples + j,
              .m_position = pos,
              .m_size = { size, j ? .73F * size : size },
              .m_angle = theta + tail,
              .m_color = { 1.F, j ? .69F : 1.F, j ? .73F : 1.F, alpha },
              .m_textureId = m_wisp->id() } );
      }
    }
  }

  auto SoulFlow::update( const Feedback& feedback, glm::vec3 chest, float dt )
      -> void
  {
    for ( const auto& cue : feedback )
      if ( cue.m_effect == Effect::Rewarded || cue.m_effect == Effect::Recover )
      {
        m_flights.push_back( { .m_gain = cue, .m_base = m_next } );
        m_next += strands * samples;
      }
    m_points.clear();
    m_recovered = false;
    unsigned arrived{};
    for ( auto& flight : m_flights )
    {
      const bool pending = flight.m_age < arrival;
      flight.m_age += dt;
      if ( pending && flight.m_age >= arrival )
      {
        arrived += flight.m_gain.m_amount;
        m_recovered |= flight.m_gain.m_effect == Effect::Recover;
      }
      trace( flight, chest );
    }
    std::erase_if( m_flights,
                   []( const Trail& t ) -> bool
                   {
                     return t.m_age >= 1.39F;
                   } );
    m_batch.setInstances( m_points );
    if ( arrived )
    {
      m_from = m_reading;
      m_goal += arrived;
      m_elapsed = 0.F;
      m_duration = static_cast< float >(
          std::min( 2.4, .33 + .17 * std::log1p( m_goal - m_from ) ) );
    }
    m_elapsed += dt;
    const auto remaining =
        static_cast< double >( std::max( 0.F, 1.F - m_elapsed / m_duration ) );
    m_reading = m_goal - ( m_goal - m_from ) * remaining * remaining;
  }

  auto SoulFlow::displayed() const -> unsigned
  {
    return static_cast< unsigned >( m_reading );
  }
  auto SoulFlow::flash() const -> float
  {
    return 1.F - glm::smoothstep( .06F, .58F, m_elapsed );
  }
  auto SoulFlow::draw( engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    if ( !m_points.empty() )
      renderer.pushParticleBatch( &m_batch );
  }
}  // namespace chaingore
