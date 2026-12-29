#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/level_sounds.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/entity.h"

namespace chaingore
{
  namespace
  {
    // The sweep tests distances to the pivot, for any yaw of the target.
    auto horizontalRadius( const engine::game::Entity& body ) -> float
    {
      const auto reach =
          body.maxDimensions() * .5F + glm::abs( body.maxDimensionsOffset() );
      return std::hypot( reach.x, reach.z );
    }
  }  // namespace

  auto Destruction::addStone( const engine::game::Entity& stone )
      -> void
  {
    m_stones.push_back( &stone );
  }

  auto Destruction::beginSwing() -> void
  {
    ++m_swingId;
    m_hasPreviousBlade = false;
    m_playedContact = false;
    m_playedFleshContact = false;
    m_playedBreak = false;
    m_playedStoneImpact = false;
  }

  auto Destruction::breakPane( Breakable& pane, glm::vec3 point ) -> void
  {
    if ( pane.shatter( point, m_debris ) )
      m_glassBroken = true;
  }

  auto Destruction::advanceBreaks( engine::game::Level& level, float dt,
                                   const LevelSounds& sounds ) -> void
  {
    m_debris.update( level, dt );
    std::erase_if( m_breaking,
                   [ & ]( Destructible* target ) -> bool
                   {
                     return !target->advanceBreaks( level, *this, dt );
                   } );
    // A direct cut and the loss of the frame can occur in the same tick.
    if ( m_glassBroken )
    {
      sounds.playGlassBreak();
      m_glassBroken = false;
    }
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

  auto Destruction::sweep( const Blade& edge, glm::vec3 attacker, int damage,
                           const LevelSounds& levelSounds ) -> void
  {
    if ( !m_hasPreviousBlade )
      m_previousBlade = edge;
    // The cutting edge is formed by two collinear volumes. Keep their
    // individual identities for combat, and the centreline for scenery.
    const auto heel = []( const Blade& blade ) -> glm::vec3
    {
      const auto& box = blade.front();
      return box.m_center - box.m_axes[ 2 ] * box.m_halfExtent.z;
    };
    const auto nose = []( const Blade& blade ) -> glm::vec3
    {
      const auto& box = blade.back();
      return box.m_center + box.m_axes[ 2 ] * box.m_halfExtent.z;
    };
    const auto base = heel( edge ), tip = nose( edge );
    const auto previousBase = heel( m_previousBlade ),
               previousTip = nose( m_previousBlade );
    const auto travel = std::max( glm::length( base - previousBase ),
                                  glm::length( tip - previousTip ) );
    const auto radius = edge.front().m_halfExtent.y;
    const auto orientation =
        []( const engine::game::CollisionBox& box ) -> glm::quat
    {
      const auto& a = box.m_axes;
      return glm::quat_cast( glm::mat3{ a[ 0 ], a[ 1 ], a[ 2 ] } );
    };
    const auto before = orientation( m_previousBlade.front() );
    const auto after = orientation( edge.front() );
    // Filter once per tick, never once per interpolation sample.
    const auto lo = glm::min( glm::min( previousBase, previousTip ),
                              glm::min( glm::min( base, tip ), attacker ) ) -
                    radius;
    const auto hi = glm::max( glm::max( previousBase, previousTip ),
                              glm::max( glm::max( base, tip ), attacker ) ) +
                    radius;
    const auto overlaps = [ & ]( glm::vec3 p, float r ) -> bool
    {
      return p.x + r >= lo.x && p.x - r <= hi.x && p.z + r >= lo.z &&
             p.z - r <= hi.z;
    };
    m_nearbyStones.clear();
    for ( const auto* stone : m_stones )
    {
      if ( overlaps( stone->position(), horizontalRadius( *stone ) ) )
        m_nearbyStones.push_back( stone );
    }
    m_nearby.clear();
    for ( const auto& target : m_targets )
    {
      if ( overlaps( target.m_body->position(), horizontalRadius( *target.m_body ) ) )
        m_nearby.push_back( target.m_target );
    }

    const int steps =
        std::max( 1, static_cast< int >( std::ceil( travel / .04F ) ) );
    for ( int i = 1; i <= steps; ++i )
    {
      const auto t = static_cast< float >( i ) / static_cast< float >( steps );
      const auto axes = glm::mat3_cast( glm::slerp( before, after, t ) );
      auto sample = edge;
      for ( std::size_t k = 0; k < edge.size(); ++k )
      {
        sample[ k ].m_axes = { axes[ 0 ], axes[ 1 ], axes[ 2 ] };
        sample[ k ].m_center =
            glm::mix( m_previousBlade[ k ].m_center, edge[ k ].m_center, t );
        sample[ k ].m_halfExtent = glm::mix( m_previousBlade[ k ].m_halfExtent,
                                             edge[ k ].m_halfExtent, t );
      }
      const auto start = heel( sample ), end = nose( sample );
      const Destructible::Cut cut{ .m_start = start,
                                   .m_end = end,
                                   .m_radius = radius,
                                   .m_edge = sample };
      // At point blank range the housing can already protrude through a wall.
      // Resolve this short section first so nothing behind it gets cut.
      const glm::vec3 grip{ attacker.x, start.y, attacker.z };
      const auto strike = [ & ]( glm::vec3 a, glm::vec3 b,
                                 bool housing ) -> bool
      {
        Destructible* target = nullptr;
        Destructible::Contact nearest{};
        auto query = cut;
        if ( housing )
          query = {
              .m_start = a, .m_end = b, .m_radius = radius, .m_edge = {} };
        for ( auto* candidate : m_nearby )
        {
          const auto hit = candidate->trace( query );
          if ( hit && ( !target || hit->m_fraction < nearest.m_fraction ) )
          {
            nearest = *hit;
            target = candidate;
          }
        }
        // The housing can block a swing but only the bar can make contact.
        const engine::game::Entity* blocker = nullptr;
        for ( const auto* stone : m_nearbyStones )
        {
          // Block the same downward reach used for low props, even when
          // the blade itself passes above the rock.
          const auto hit = traceScenery( *stone, a, b, radius, lowPropReach );
          if ( hit && ( ( !target && !blocker ) ||
                        hit->m_fraction <= nearest.m_fraction ) )
          {
            blocker = stone;
            nearest = *hit;
          }
        }
        if ( blocker )
        {
          if ( !m_playedStoneImpact &&
               traceScenery( *blocker, start, end, radius ) )
          {
            levelSounds.playStoneImpact();
            m_playedStoneImpact = true;
          }
          return true;
        }
        if ( !target )
          return false;
        if ( housing )
        {
          const auto hit = target->trace( cut );
          if ( !hit )
            return true;
          nearest = *hit;
        }
        nearest.m_bladeTravel = glm::mix(
            base - previousBase, tip - previousTip, nearest.m_fraction );
        nearest.m_damage = damage;
        target->cut( nearest, attacker, m_swingId, m_debris );
        if ( std::ranges::find( m_breaking, target ) == m_breaking.end() )
          m_breaking.push_back( target );
        if ( nearest.m_impact == Destructible::Impact::Flesh )
        {
          if ( !m_playedFleshContact )
          {
            levelSounds.playFleshContact();
            m_playedFleshContact = true;
          }
          return true;
        }
        if ( !m_playedContact )
        {
          levelSounds.playSawContact();
          m_playedContact = true;
        }
        if ( nearest.m_impact == Destructible::Impact::Glass )
          m_glassBroken = true;
        else if ( nearest.m_impact == Destructible::Impact::Solid &&
                  !m_playedBreak )
        {
          levelSounds.playWallBreak();
          m_playedBreak = true;
        }
        return true;
      };
      if ( !strike( grip, start, true ) )
        strike( start, end, false );
    }
    m_hasPreviousBlade = true;
    m_previousBlade = edge;
  }
}  // namespace chaingore
