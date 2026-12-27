#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <vector>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/level_sounds.h"
#include "engine/game/entity.h"

namespace chaingore
{
  auto Destruction::registerTarget( Destructible& target,
                                    const engine::game::Entity& body ) -> void
  {
    // Includes every yaw. Only the exact local shapes decide what is hit.
    const auto extent = body.maxDimensions();
    m_targets.push_back(
        { .m_target = &target,
          .m_body = &body,
          .m_radius = .5F * std::hypot( extent.x, extent.z ) } );
  }

  auto Destruction::beginSwing() -> void
  {
    ++m_swingId;
    m_hasPreviousBlade = false;
    m_playedImpact = false;
  }

  auto Destruction::advanceBreaks( engine::game::Level& level, float dt )
      -> void
  {
    m_debris.update( dt );
    std::erase_if( m_breaking,
                   [ & ]( Destructible* target ) -> bool
                   {
                     return !target->advanceBreaks( level, *this, dt );
                   } );
  }

  auto Destruction::debris() -> Debris&
  {
    return m_debris;
  }

  auto Destruction::draw(
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    m_debris.draw( renderer );
  }

  auto Destruction::sweep( glm::vec3 base, glm::vec3 tip, glm::vec3 attacker,
                           const LevelSounds& levelSounds ) -> void
  {
    if ( !m_hasPreviousBlade )
    {
      m_previousBase = base;
      m_previousTip = tip;
    }
    const auto travel = std::max( glm::length( base - m_previousBase ),
                                  glm::length( tip - m_previousTip ) );
    constexpr float radius = .045F;
    // Filter once per tick, never once per interpolation sample.
    const auto lo = glm::min( glm::min( m_previousBase, m_previousTip ),
                              glm::min( glm::min( base, tip ), attacker ) ) -
                    radius;
    const auto hi = glm::max( glm::max( m_previousBase, m_previousTip ),
                              glm::max( glm::max( base, tip ), attacker ) ) +
                    radius;
    m_nearby.clear();
    for ( const auto& target : m_targets )
    {
      const auto p = target.m_body->position();
      const float r = target.m_radius;
      if ( p.x + r >= lo.x && p.x - r <= hi.x && p.z + r >= lo.z &&
           p.z - r <= hi.z )
        m_nearby.push_back( target.m_target );
    }

    const int steps =
        std::max( 1, static_cast< int >( std::ceil( travel / .04F ) ) );
    for ( int i = 1; i <= steps; ++i )
    {
      const auto t = static_cast< float >( i ) / static_cast< float >( steps );
      const auto start = glm::mix( m_previousBase, base, t );
      const auto end = glm::mix( m_previousTip, tip, t );
      // At point blank range the housing can already protrude through a wall.
      // Resolve this short section first so nothing behind it gets cut.
      const glm::vec3 grip{ attacker.x, start.y, attacker.z };
      const auto strike = [ & ]( glm::vec3 a, glm::vec3 b ) -> bool
      {
        Destructible* target = nullptr;
        Destructible::Contact nearest{};
        for ( auto* candidate : m_nearby )
        {
          const auto hit = candidate->trace( a, b, radius );
          if ( hit && ( !target || hit->m_fraction < nearest.m_fraction ) )
          {
            nearest = *hit;
            target = candidate;
          }
        }
        if ( !target )
          return false;
        target->cut( nearest, attacker, m_swingId, m_debris );
        if ( std::ranges::find( m_breaking, target ) == m_breaking.end() )
          m_breaking.push_back( target );
        if ( !nearest.m_soft && !m_playedImpact )
        {
          levelSounds.playWallContact();
          levelSounds.playWallBreak();
          m_playedImpact = true;
        }
        return true;
      };
      if ( !strike( grip, start ) )
        strike( start, end );
    }
    m_hasPreviousBlade = true;
    m_previousBase = base;
    m_previousTip = tip;
  }
}  // namespace chaingore
