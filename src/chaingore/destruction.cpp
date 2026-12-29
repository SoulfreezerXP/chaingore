#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <vector>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/level_sounds.h"
#include "engine/game/collidable_model_entity.h"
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

  auto Destruction::addStone( const engine::game::CollidableModelEntity& stone )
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

  auto Destruction::sweep( glm::vec3 base, glm::vec3 tip, glm::vec3 attacker,
                           int damage, const LevelSounds& levelSounds ) -> void
  {
    if ( !m_hasPreviousBlade )
    {
      m_previousBase = base;
      m_previousTip = tip;
    }
    const auto travel = std::max( glm::length( base - m_previousBase ),
                                  glm::length( tip - m_previousTip ) );
    constexpr float radius = .065F;
    // Filter once per tick, never once per interpolation sample.
    const auto lo = glm::min( glm::min( m_previousBase, m_previousTip ),
                              glm::min( glm::min( base, tip ), attacker ) ) -
                    radius;
    const auto hi = glm::max( glm::max( m_previousBase, m_previousTip ),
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
      const auto size = stone->maxDimensions();
      if ( overlaps( stone->position(), .5F * std::hypot( size.x, size.z ) ) )
        m_nearbyStones.push_back( stone );
    }
    m_nearby.clear();
    for ( const auto& target : m_targets )
    {
      if ( overlaps( target.m_body->position(), target.m_radius ) )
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
      const auto strike = [ & ]( glm::vec3 a, glm::vec3 b,
                                 bool housing ) -> bool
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
        // The housing can block a swing but only the bar can make contact.
        const engine::game::CollidableModelEntity* blocker = nullptr;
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
          const auto hit = target->trace( start, end, radius );
          if ( !hit )
            return true;
          nearest = *hit;
        }
        nearest.m_bladeTravel = glm::mix(
            base - m_previousBase, tip - m_previousTip, nearest.m_fraction );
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
    m_previousBase = base;
    m_previousTip = tip;
  }
}  // namespace chaingore
