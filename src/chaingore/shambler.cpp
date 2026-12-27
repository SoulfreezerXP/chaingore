#include "shambler.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/player.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "segment_box.h"

namespace chaingore
{
  namespace
  {
    constexpr float fullTurn = 2.F * std::numbers::pi_v< float >;
    // Foot travel and duration authored in the Shamble cycle.
    constexpr float cycleSpeed = .84F / 1.64F;
  }  // namespace

  Shambler::Shambler( std::shared_ptr< const engine::game::Model > model,
                      std::shared_ptr< const engine::game::Model > canvas,
                      const Player& player, glm::vec3 home,
                      glm::vec3 destination, float pace )
      : CollidableModelEntity{ std::move( model ) },
        m_canvas{ std::move( canvas ) },
        m_player{ player },
        m_home{ home },
        m_destination{ destination },
        m_pace{ pace }
  {
    setPosition( home + glm::vec3{ 0, naturalDimensions().y * .5F, 0 } );
    const auto heading = destination - home;
    setRotation( { 0, std::atan2( heading.x, heading.z ), 0 } );
    setCollisionShapes( { { .m_dimensions = { .52F, 1.63F, .46F },
                            .m_rotateWithEntity = false } } );
    setUpdatePolicy( engine::game::UpdatePolicy::Near );
    setAnimation( "Shamble", 0.F );
    setAnimationSpeed( pace );
  }

  auto Shambler::update( double deltaTime ) -> void
  {
    const auto dt = static_cast< float >( deltaTime );
    if ( !( dt > 0.F ) )
      return;
    auto toPlayer = m_player.position() - position();
    toPlayer.y = 0;
    const float range = glm::length( toPlayer );
    m_approaching = range < ( m_approaching ? 7.5F : 5.25F );
    auto heading = m_approaching ? toPlayer : m_destination - position();
    heading.y = 0;
    if ( !m_approaching && glm::length( heading ) < .45F )
      std::swap( m_destination, m_home );

    const float yaw = rotation().y;
    const float goal =
        m_detourTime > 0 ? m_detourYaw : std::atan2( heading.x, heading.z );
    const float turn = std::remainder( goal - yaw, fullTurn );
    const float facing = yaw + std::clamp( turn, -2.35F * dt, 2.35F * dt );
    setRotation( { 0, std::remainder( facing, fullTurn ), 0 } );
    m_detourTime = std::max( 0.F, m_detourTime - dt );

    const float step = cycleSpeed * m_pace * dt;
    const auto start = position();
    if ( range > 1.08F && std::abs( turn ) < 1.F )
    {
      setPosition( start +
                   glm::vec3{ std::sin( facing ), 0, std::cos( facing ) } *
                       step );
      if ( glm::length( position() - start ) < step * .18F &&
           m_detourTime == 0 )
      {
        // Slide along the obstruction and try the original heading again.
        m_detourYaw = facing + ( id() % 2 == 0 ? 1.66F : -1.66F );
        m_detourTime = 1.85F;
      }
    }
    const float progress = glm::length( position() - start ) / step;
    const bool walking = progress > .12F;
    setAnimation( walking ? "Shamble" : "Sway", .14F );
    setAnimationSpeed( m_pace * ( walking ? progress : 1.F ) );
    ModelEntity::update( deltaTime );
  }

  auto Shambler::trace( glm::vec3 base, glm::vec3 tip, float radius ) const
      -> std::optional< Contact >
  {
    if ( collisionShapes().empty() )
      return std::nullopt;
    const auto origin = base - position();
    const auto delta = tip - base;
    const auto entry = segmentBoxEntry(
        origin, delta, collisionShapes().front().m_dimensions * .5F + radius );
    if ( !entry )
      return std::nullopt;
    return Contact{ .m_fraction = *entry,
                    .m_localPoint = origin + *entry * delta,
                    .m_soft = true };
  }

  auto Shambler::cut( Contact hit, glm::vec3 attacker, std::uint64_t,
                      Debris& debris ) -> void
  {
    if ( collisionShapes().empty() )
      return;
    setCollisionShapes( {} );
    setUpdatePolicy( engine::game::UpdatePolicy::Never );
    setAnimation( "Collapse", .045F, false );
    setAnimationSpeed( 1.F );

    const auto center = position() + hit.m_localPoint;
    const auto forward = position() - attacker;
    for ( int i = 0; i < 13; ++i )
    {
      const auto angle = static_cast< float >( i ) * 2.4F;
      const float c = std::cos( angle ), s = std::sin( angle );
      const auto speed =
          forward + glm::vec3{ c * 2.7F,
                               1.2F + static_cast< float >( i % 5 ) * .84F,
                               s * 2.7F };
      debris.launch( m_canvas, center, speed, { 13.F * s, 16.F * c, 12 }, .025F,
                     { angle, 0, angle } );
    }
  }

  auto Shambler::advanceBreaks( engine::game::Level&, Destruction&, float dt )
      -> bool
  {
    // The animation finishes even if the player immediately turns away.
    m_fallTime += dt;
    ModelEntity::update( static_cast< double >( dt ) );
    setOpacity( 1.F - glm::smoothstep( .72F, 1.25F, m_fallTime ) );
    if ( m_fallTime < 1.25F )
      return true;
    setVisible( false );
    return false;
  }
}  // namespace chaingore
