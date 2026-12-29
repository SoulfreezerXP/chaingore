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

#include "chaingore/combat.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "chaingore/gore_balance.h"
#include "chaingore/player.h"
#include "engine/game/animation.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/particle_emitter.h"
#include "gore.h"
#include "melee.h"

namespace chaingore
{
  namespace
  {
    constexpr float releaseTime = .26F;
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

  }  // namespace

  Shambler::Shambler( std::shared_ptr< const engine::game::Model > model,
                      Gore gore, const LevelSounds& sounds, Player& player,
                      glm::vec3 home, glm::vec3 destination, float pace,
                      ShamblerProfile profile )
      : ModelEntity{ std::move( model ), CollisionMode::Horizontal },
        m_gore{ std::move( gore ) },
        m_sounds{ sounds },
        m_player{ player },
        m_profile{ profile },
        m_body{ profile.m_health },
        m_home{ home },
        m_destination{ destination },
        m_pace{ pace },
        m_walkSpeed{
            cycleSpeed( this->model(), "Shamble", profile.m_walkStride ) },
        m_runSpeed{ profile.m_runStride > 0 ? cycleSpeed( this->model(), "Rush",
                                                          profile.m_runStride )
                                            : 0.F }
  {
    setPosition( home + glm::vec3{ 0, naturalDimensions().y * .5F, 0 } );
    const auto heading = destination - home;
    setRotation( { 0, std::atan2( heading.x, heading.z ), 0 } );
    setUpdatePolicy( engine::game::UpdatePolicy::Near );
    setAnimation( "Shamble", 0.F );
    setAnimationSpeed( pace );
  }

  auto Shambler::equip( engine::game::ModelEntity& weapon,
                        std::string_view socket ) -> void
  {
    m_equipment.push_back(
        { .m_weapon = &weapon, .m_socketBoneIndex = boneIndex( socket ) } );
    placeEquipment();
  }

  auto Shambler::placeEquipment() const -> void
  {
    for ( const auto& item : m_equipment )
      item.m_weapon->placeAtBone( *this, item.m_socketBoneIndex );
  }

  auto Shambler::clearToPlayer() const -> bool
  {
    auto from = position();
    from.y = m_player.position().y;
    const auto hit = level().traceSegment( from, m_player.position(), this );
    return !hit || hit->m_entity == &m_player;
  }

  auto Shambler::beginAttack() -> void
  {
    m_backstepTime = 0.F;
    m_alternate = !m_alternate && m_profile.m_alternate.has_value();
    const auto& attack =
        m_alternate ? *m_profile.m_alternate : m_profile.m_attack;
    const auto duration = m_swing.emplace( model(), *this, attack ).duration();
    // A full-body clip can blend out of a frozen contact pose on a block.
    setAnimation( attack.m_clip, .075F, false );
    setAnimationSpeed( 1.F );
    m_dustIn = m_profile.m_groundImpact && !m_alternate ? .56F * duration : 0.F;
    m_cooldown = duration + m_profile.m_recovery;
  }

  auto Shambler::advanceAttack( MeleeSwing& swing, float dt ) -> void
  {
    const auto guard = m_player.guardWeapon( swing.damage(),
                                             m_player.position() - position() );
    while ( dt > 0.F )
    {
      const auto step = swing.stepSize( dt );
      ModelEntity::update( static_cast< double >( step ) );
      dt -= step;
      placeEquipment();
      const auto contact = swing.sample( m_player, guard, step );
      if ( contact && m_player.health().alive() && clearToPlayer() )
      {
        strike( contact->m_point, swing.damage() );
        if ( m_rebound > 0.F )
        {
          m_swing.reset();
          return;
        }
      }
      if ( m_dustIn > 0.F )
      {
        m_dustIn -= step;
        if ( m_dustIn <= 0.F )
        {
          const glm::vec3 forward{ std::sin( rotation().y ), 0,
                                   std::cos( rotation().y ) };
          auto point = position() + forward * ( .83F * m_profile.m_reach );
          point.y = .065F;
          m_profile.m_groundImpact->setPosition( point );
          m_profile.m_groundImpact->emit( 18 );
          m_sounds.playStoneImpact();
        }
      }
      if ( swing.finished() )
      {
        m_swing.reset();
        setAnimation( "Sway", .12F );
        return;
      }
    }
  }

  auto Shambler::strike( glm::vec3 contact, int damage ) -> void
  {
    const auto offset = m_player.position() - position();
    switch ( m_player.takeHit( damage, offset, m_profile.m_push ) )
    {
      case HitResult::Miss:
        return;
      case HitResult::Blocked:
        // Freeze the outgoing clip before blending away. The blade cannot
        // continue its swing through the defender during the blend.
        m_rebound = .08F + releaseTime;
        setAnimationSpeed( 0.F );
        setAnimation( "Sway", releaseTime );
        setAnimationSpeed( 1.F );
        m_body.hit( 0, -offset, m_profile.m_recoil * 2.F );
        if ( auto* sparks = m_profile.m_guardSparks )
        {
          sparks->setPosition( contact );
          sparks->emit( 14 );
        }
        m_sounds.playGuardImpact();
        return;
      case HitResult::Wounded:
        m_gore.wound( contact, glm::normalize( offset ) );
        m_sounds.playWound();
    }
  }

  auto Shambler::update( double deltaTime ) -> void
  {
    advance( deltaTime );
    placeEquipment();
  }

  auto Shambler::advance( double deltaTime ) -> void
  {
    const auto dt = static_cast< float >( deltaTime );
    if ( !( dt > 0.F ) )
      return;
    m_cooldown = std::max( 0.F, m_cooldown - dt );
    if ( m_rebound > 0.F )
    {
      if ( m_rebound <= releaseTime )
      {
        m_body.recoil( *this, dt );
        ModelEntity::update( deltaTime );
      }
      m_rebound = std::max( 0.F, m_rebound - dt );
      return;
    }
    m_body.recoil( *this, dt );
    if ( m_swing )
    {
      advanceAttack( *m_swing, dt );
      return;
    }
    if ( !activeOverlayName().empty() )
    {
      ModelEntity::update( deltaTime );
      return;
    }
    auto toPlayer = m_player.position() - position();
    toPlayer.y = 0;
    const float range = glm::length( toPlayer );
    m_approaching =
        m_player.health().alive() &&
        range < m_profile.m_followRange * ( m_approaching ? 1.F : .7F ) &&
        ( m_approaching || clearToPlayer() );
    auto heading = m_approaching ? toPlayer : m_destination - position();
    heading.y = 0;
    if ( !m_approaching && glm::length( heading ) < .45F )
      std::swap( m_destination, m_home );

    const float yaw = rotation().y;
    const float goal =
        m_detourTime > 0 ? m_detourYaw : std::atan2( heading.x, heading.z );
    const float turn = std::remainder( goal - yaw, fullTurn );
    const float turnStep = std::clamp( turn, -2.35F * dt, 2.35F * dt );
    const float facing = yaw + turnStep;
    setRotation( { 0, std::remainder( facing, fullTurn ), 0 } );
    m_detourTime = std::max( 0.F, m_detourTime - dt );

    // Give a long weapon room for its edge to reach a close target.
    if ( m_approaching && range + .01F < m_profile.m_spacing &&
         m_backstepTime < .6F && std::abs( turn ) < .55F )
    {
      m_backstepTime += dt;
      const float step =
          std::min( m_profile.m_spacing - range, m_walkSpeed * dt );
      setPosition( position() -
                   glm::vec3{ std::sin( facing ), 0, std::cos( facing ) } *
                       step );
      setAnimation( "Shamble", .12F );
      setAnimationSpeed( 1.F );
      ModelEntity::update( deltaTime );
      return;
    }
    if ( m_approaching && range <= m_profile.m_reach &&
         std::abs( turn - turnStep ) < .075F && m_cooldown <= 0.F &&
         clearToPlayer() )
    {
      beginAttack();
      return;
    }
    const auto start = position();
    const float stopRange =
        std::max( m_profile.m_reach * .9F, m_profile.m_spacing );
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
        origin.y -= .4F * naturalDimensions().y;
        const float reach = naturalDimensions().x * 1.25F;
        const auto clearance = [ & ]( float sign ) -> float
        {
          const auto hit = level().traceSegment(
              origin, origin + side * ( sign * reach ), this );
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

  auto Shambler::trace( const Cut& cut ) const -> std::optional< Contact >
  {
    if ( !m_body.alive() )
      return std::nullopt;
    for ( const auto& edge : cut.m_edge )
    {
      const auto contact = contactWith( edge );
      if ( !contact )
        continue;
      const auto delta = cut.m_end - cut.m_start;
      const auto fraction = glm::dot( contact->m_point - cut.m_start, delta ) /
                            glm::dot( delta, delta );
      return Contact{ .m_fraction = glm::clamp( fraction, 0.F, 1.F ),
                      .m_localPoint = contact->m_point - position(),
                      .m_impact = Impact::Flesh,
                      .m_sourceCollisionShapeName = contact->m_source,
                      .m_targetCollisionShapeName = contact->m_target };
    }
    return std::nullopt;
  }

  auto Shambler::cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId,
                      Debris& debris ) -> void
  {
    // A single swing can sample the same body many times across ticks.
    if ( !m_body.alive() || collisionMesh().empty() || swingId == m_lastSwing )
      return;
    m_lastSwing = swingId;
    m_body.hit( hit.m_damage, position() - attacker, m_profile.m_recoil );
    m_approaching = true;
    if ( m_body.alive() )
    {
      m_gore.cut( position() + hit.m_localPoint, attacker - position(),
                  hit.m_damage );
      // A blade hit never cancels a committed enemy attack.
      if ( !m_swing && m_rebound <= 0.F && activeOverlayName().empty() &&
           !m_profile.m_flinch.empty() && m_cooldown > 0.F )
        playOverlay( m_profile.m_flinch, .065F );
      return;
    }
    m_player.gore().credit( { .m_amount = m_profile.m_reward,
                              .m_origin = position() + hit.m_localPoint } );
    m_gore.burst( position() + hit.m_localPoint, position() - attacker,
                  hit.m_bladeTravel, debris );
    m_swing.reset();
    stopAnimation();
    setCollisionMesh( {} );
    setUpdatePolicy( engine::game::UpdatePolicy::Never );
    setAnimation( "Collapse", .045F, false );
    setAnimationSpeed( 1.F );
  }

  auto Shambler::advanceBreaks( engine::game::Level&, Destruction&, float dt )
      -> bool
  {
    // The level still updates living targets, including their flinch.
    if ( m_body.alive() )
      return false;
    // The animation finishes even if the player immediately turns away.
    constexpr float collapse = .38F;
    if ( m_fallTime < collapse && m_fallTime + dt >= collapse )
      m_gore.bleed( position() );
    m_fallTime += dt;
    ModelEntity::update( static_cast< double >( dt ) );
    setOpacity( 1.F - glm::smoothstep( .72F, 1.25F, m_fallTime ) );
    placeEquipment();
    for ( const auto& item : m_equipment )
    {
      item.m_weapon->setOpacity( opacity() );
      item.m_weapon->setVisible( m_fallTime < 1.25F );
    }
    if ( m_fallTime < 1.25F )
      return true;
    setVisible( false );
    return false;
  }
}  // namespace chaingore
