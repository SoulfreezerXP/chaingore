#include "chaingore/gore_flow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <numbers>
#include <vector>

#include "chaingore/gore_balance.h"
#include "engine/game/asset_manager_interface.h"

namespace chaingore
{
  namespace
  {
    constexpr int threads = 7;
    constexpr int segments = 10;
    constexpr float arrival = .90F;
    constexpr float lifetime = 1.39F;
  }  // namespace

  auto GoreFlow::load( engine::game::AssetManagerInterface& assets ) -> void
  {
    m_streams.clear();
    m_particles.clear();
    m_particles.reserve( threads * segments * 3 );
    m_batch.setInstances( {} );
    m_wisp = assets.loadTexture( "gore-wisp" );
  }

  auto GoreFlow::update( const GoreBalance& balance, glm::vec3 chest, float dt )
      -> Arrival
  {
    for ( const auto& gain : balance.gains() )
    {
      m_streams.push_back( { .m_gain = gain, .m_serial = m_next } );
      m_next += static_cast< std::uint64_t >( threads * segments );
    }
    Arrival result;
    m_particles.clear();
    for ( auto& stream : m_streams )
    {
      const auto before = stream.m_age;
      stream.m_age += dt;
      if ( before < arrival && stream.m_age >= arrival )
      {
        result.m_amount += stream.m_gain.m_amount;
        result.m_recovered |= stream.m_gain.m_recovered;
      }
      trace( stream, chest );
    }
    std::erase_if( m_streams,
                   []( const Stream& s ) -> bool
                   {
                     return s.m_age >= lifetime;
                   } );
    m_batch.setInstances( m_particles );
    return result;
  }

  auto GoreFlow::trace( const Stream& stream, glm::vec3 chest ) -> void
  {
    // Each strand curls out of the hit point and converges on the moving
    // chest. The tail samples the same curve a little behind its head.
    const float radius = stream.m_gain.m_recovered ? 1.26F : 1.03F;
    for ( int i = 0; i < threads; ++i )
    {
      const float phase = static_cast< float >( i ) * 2.39996F;
      const float delay = .12F + static_cast< float >( i ) * .031F;
      const float lift = .88F + .47F * std::sin( phase );
      for ( int j = 0; j < segments; ++j )
      {
        const float tail = static_cast< float >( j ) / segments;
        const float t = ( stream.m_age - delay - .24F * tail ) / .78F;
        if ( t <= 0.F || t >= 1.F )
          continue;
        const float arc = std::sin( std::numbers::pi_v< float > * t );
        const float angle = phase + 3.1F * t;
        const glm::vec3 offset{ std::cos( angle ), lift, std::sin( angle ) };
        const auto pos = glm::mix( stream.m_gain.m_origin, chest, t * t ) +
                         offset * ( radius * arc );
        const bool tip = j == 0;
        const float size = ( tip ? .53F : .60F ) * ( 1.F - .53F * tail ) *
                           ( .55F + .65F * arc );
        const float opacity = std::min( 1.F, 5.F * arc ) * ( 1.F - tail );
        const auto serial =
            stream.m_serial + static_cast< std::uint64_t >( i * segments + j );
        m_particles.push_back(
            { .m_serial = serial,
              .m_position = pos,
              .m_size = { size, tip ? size : .73F * size },
              .m_angle = angle + tail,
              .m_color = { 1.F, tip ? 1.F : .69F, tip ? 1.F : .73F,
                           opacity * ( tip ? 1.F : .76F ) },
              .m_textureId = m_wisp->id() } );
      }
    }
  }

  auto GoreFlow::draw( engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    if ( !m_particles.empty() )
      m_batch.draw( renderer );
  }
}  // namespace chaingore
