#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "chaingore/destructible.h"

namespace chaingore
{
  auto Destruction::add( Destructible& target ) -> void
  {
    m_targets.push_back( &target );
  }

  auto Destruction::beginSwing() -> void
  {
    ++m_swingId;
    m_hasPreviousBlade = false;
  }

  auto Destruction::advanceBreaks(
      engine::game::Level& level,
      engine::game::SoundManagerInterface& soundManager, float dt ) -> void
  {
    for ( auto* target : m_targets )
      target->advanceBreaks( level, soundManager, dt );
  }

  auto Destruction::sweep( glm::vec3 base, glm::vec3 tip, glm::vec3 attacker,
                           engine::game::SoundManagerInterface& soundManager )
      -> void
  {
    const auto travel = m_hasPreviousBlade
                            ? std::max( glm::length( base - m_previousBase ),
                                        glm::length( tip - m_previousTip ) )
                            : 0.F;
    const int steps =
        std::max( 1, static_cast< int >( std::ceil( travel / .04F ) ) );
    for ( int i = 1; i <= steps; ++i )
    {
      const auto t = static_cast< float >( i ) / static_cast< float >( steps );
      const auto start = glm::mix( m_previousBase, base, t );
      const auto end = glm::mix( m_previousTip, tip, t );
      Destructible* target = nullptr;
      Destructible::Contact nearest{};
      for ( auto* candidate : m_targets )
      {
        const auto hit = candidate->trace( start, end, .035F );
        if ( hit && ( !target || hit->m_fraction < nearest.m_fraction ) )
        {
          nearest = *hit;
          target = candidate;
        }
      }
      if ( target )
        target->cut( nearest, attacker, m_swingId, soundManager );
    }
    m_hasPreviousBlade = true;
    m_previousBase = base;
    m_previousTip = tip;
  }
}  // namespace chaingore
