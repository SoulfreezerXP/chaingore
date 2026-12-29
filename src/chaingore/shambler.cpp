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
#include <stdexcept>
#include <string_view>
#include <utility>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/player.h"
#include "engine/game/animation.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "gore.h"
#include "segment_box.h"

namespace chaingore
{
  namespace
  {
    constexpr float fullTurn = 2.F * std::numbers::pi_v< float >;

    auto cycleSpeed( const engine::game::Model& model, std::string_view name,
                     float stride ) -> float
    {
      const auto& clips = model.data().m_animations;
      const auto clip =
          std::ranges::find( clips, name, &engine::game::Animation::m_name );
      if ( clip == clips.end() || clip->m_duration <= 0 || stride <= 0 )
        throw std::invalid_argument( "Expected a walking or running cycle" );
      return stride / clip->m_duration;
    }

    // Both actors use a centred body box. Leave enough room to face each
    // other from any direction, independently of weapons and animation.
    auto bodyRadius( const engine::game::CollidableModelEntity& actor ) -> float
    {
      const auto& shapes = actor.collisionShapes();
      if ( shapes.empty() )
        return 0.F;
      const auto& body = shapes.front().m_dimensions;
      return .5F * std::hypot( body.x, body.z );
    }
  }  // namespace

  Shambler::Shambler( std::shared_ptr< const engine::game::Model > model,
                      Gore gore, const Player& player, glm::vec3 home,
                      glm::vec3 destination, float pace,
                      ShamblerProfile profile )
      : CollidableModelEntity{ std::move( model ) },
        m_gore{ std::move( gore ) },
        m_player{ player },
        m_home{ home },
        m_destination{ destination },
        m_pace{ pace },
        m_walkSpeed{
            cycleSpeed( this->model(), "Shamble", profile.m_walkStride ) },
        m_runSpeed{ profile.m_runStride > 0 ? cycleSpeed( this->model(), "Rush",
                                                          profile.m_runStride )
                                            : 0.F },
        m_followRange{ profile.m_followRange },
        m_recoils{ profile.m_recoils }
  {
    setPosition( home + glm::vec3{ 0, naturalDimensions().y * .5F, 0 } );
    const auto heading = destination - home;
    setRotation( { 0, std::atan2( heading.x, heading.z ), 0 } );
    setCollisionShapes(
        { { .m_dimensions = profile.m_body, .m_rotateWithEntity = false } } );
    setUpdatePolicy( engine::game::UpdatePolicy::Near );
    setAnimation( "Shamble", 0.F );
    setAnimationSpeed( pace );
  }

  auto Shambler::update( double deltaTime ) -> void
  {
    const auto dt = static_cast< float >( deltaTime );
    if ( !( dt > 0.F ) )
      return;
    if ( !activeOverlayName().empty() )
    {
      ModelEntity::update( deltaTime );
      return;
    }
    auto toPlayer = m_player.position() - position();
    toPlayer.y = 0;
    const float range = glm::length( toPlayer );
    m_approaching = range < m_followRange * ( m_approaching ? 1.F : .7F );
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

    const auto start = position();
    const float stopRange =
        std::max( 1.08F, bodyRadius( *this ) + bodyRadius( m_player ) );
    // Break into a run only on a straight approach. Walk through turns.
    m_running = m_approaching && m_runSpeed > 0 && m_detourTime == 0 &&
                std::abs( turn ) < .55F &&
                range > stopRange + ( m_running ? 1.6F : 3.2F );
    const float step = ( m_running ? m_runSpeed : m_walkSpeed ) * m_pace * dt;
    if ( range > stopRange && std::abs( turn ) < 1.F )
    {
      setPosition( start +
                   glm::vec3{ std::sin( facing ), 0, std::cos( facing ) } *
                       step );
      if ( glm::length( position() - start ) < step * .18F &&
           m_detourTime == 0 )
      {
        // Check the available space at shin height only when stuck. The
        // actual move still sweeps the full body along the chosen side.
        const auto side =
            glm::vec3{ std::cos( facing ), 0, -std::sin( facing ) };
        auto origin = position();
        origin.y -= .4F * collisionShapes().front().m_dimensions.y;
        const float reach = 2.5F * bodyRadius( *this );
        const auto clearance = [ & ]( float sign )
        {
          const auto hit =
              level().traceSegment( origin, origin + side * ( sign * reach ) );
          return hit ? glm::length( hit->m_point - origin ) : reach;
        };
        m_detourYaw =
            facing + ( clearance( 1 ) >= clearance( -1 ) ? 1.66F : -1.66F );
        m_detourTime = 1.85F;
      }
    }
    const float progress = glm::length( position() - start ) / step;
    const bool walking = progress > .12F;
    const auto gait = m_running ? "Rush" : "Shamble";
    setAnimation( walking ? gait : "Sway", .14F );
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
                    .m_impact = Impact::Flesh };
  }

  auto Shambler::cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
                      Debris& debris ) -> void
  {
    // A single swing can sample the same body many times across ticks.
    if ( collisionShapes().empty() || swingId == m_lastSwing )
      return;
    m_lastSwing = swingId;
    if ( !activeOverlayName().empty() )
      return;
    m_gore.burst( position() + hit.m_localPoint, position() - attacker,
                  hit.m_bladeTravel, debris );
    if ( m_recoils > 0 )
    {
      --m_recoils;
      setAnimation( "Sway", .08F );
      playOverlay( "Recoil", .065F );
      return;
    }
    setCollisionShapes( {} );
    setUpdatePolicy( engine::game::UpdatePolicy::Never );
    setAnimation( "Collapse", .045F, false );
    setAnimationSpeed( 1.F );
  }

  auto Shambler::advanceBreaks( engine::game::Level&, Destruction&, float dt )
      -> bool
  {
    // The level still updates living targets, including their flinch.
    if ( !collisionShapes().empty() )
      return false;
    // The animation finishes even if the player immediately turns away.
    constexpr float collapse = .38F;
    if ( m_fallTime < collapse && m_fallTime + dt >= collapse )
      m_gore.bleed( position() );
    m_fallTime += dt;
    ModelEntity::update( static_cast< double >( dt ) );
    setOpacity( 1.F - glm::smoothstep( .72F, 1.25F, m_fallTime ) );
    if ( m_fallTime < 1.25F )
      return true;
    setVisible( false );
    return false;
  }
}  // namespace chaingore
