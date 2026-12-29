#include "chaingore/targeting.h"

#include <cmath>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <limits>
#include <optional>

#include "chaingore/combat.h"
#include "engine/game/camera.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"

namespace chaingore
{
  namespace
  {
    auto project( glm::vec3 point, const engine::game::Camera& camera,
                  float aspect ) -> std::optional< glm::vec2 >
    {
      if ( aspect <= 0.F )
        return {};
      const auto p = camera.projectionMatrix( aspect ) * camera.viewMatrix() *
                     glm::vec4{ point, 1.F };
      if ( p.w <= 0.F || std::abs( p.x ) > p.w || std::abs( p.y ) > p.w ||
           std::abs( p.z ) > p.w )
        return {};
      return glm::vec2{ .5F + .5F * p.x / p.w, .5F - .5F * p.y / p.w };
    }

    auto visible( const Targeting::View& view,
                  const engine::game::Entity& body ) -> bool
    {
      const auto hit = view.m_level.traceSegment(
          view.m_player.position() + glm::vec3{ 0, .4F, 0 }, body.position(),
          &view.m_player );
      return !hit || hit->m_entity == &body;
    }
  }  // namespace

  auto Targeting::add( const engine::game::Entity& body,
                       const Combatant& health ) -> void
  {
    m_candidates.push_back( { .m_body = &body, .m_health = &health } );
  }

  auto Targeting::clear() -> void
  {
    m_selected = {};
    m_occluded = m_settle = 0.F;
    m_motion = {};
  }

  auto Targeting::target() const -> const engine::game::Entity*
  {
    return m_selected.m_health && m_selected.m_health->alive()
               ? m_selected.m_body
               : nullptr;
  }

  auto Targeting::toggle( const View& view ) -> void
  {
    const bool release = target() != nullptr;
    clear();
    if ( !release )
      select( view, {} );
  }

  auto Targeting::switchTarget( const View& view, glm::vec2 direction ) -> void
  {
    if ( target() && direction != glm::vec2{} )
      select( view, glm::normalize( direction ) );
  }

  auto Targeting::select( const View& view, glm::vec2 gesture ) -> void
  {
    const auto origin =
        marker( view.m_camera, view.m_aspect ).value_or( glm::vec2{ .5F } );
    float best = std::numeric_limits< float >::max();
    Candidate choice{};
    for ( const auto& candidate : m_candidates )
    {
      const auto& body = *candidate.m_body;
      if ( &body == target() || !candidate.m_health->alive() ||
           !body.isVisible() )
        continue;
      const float range =
          glm::distance( view.m_player.position(), body.position() );
      if ( range > 16.F )
        continue;
      auto point = project( body.position(), view.m_camera, view.m_aspect );
      // A tall opponent can be in plain view with its chest above the frame.
      if ( !point )
        point = project(
            body.position() - glm::vec3{ 0, .4F * body.dimensions().y, 0 },
            view.m_camera, view.m_aspect );
      if ( !point )
        continue;

      const auto offset = ( *point - origin ) * glm::vec2{ view.m_aspect, 1.F };
      // In an elevated camera, distance up the screen is less important
      // than keeping the enemy straight ahead.
      float score = 12.F * std::abs( offset.x ) + 2.F * std::abs( offset.y ) +
                    .24F * range;
      if ( gesture != glm::vec2{} )
      {
        const float gap = glm::length( offset );
        const float along = glm::dot( offset, gesture );
        if ( gap < .012F || along < .56F * gap )
          continue;
        score = gap + .6F * ( 1.F - along / gap ) + .013F * range;
      }
      if ( score < best && visible( view, body ) )
      {
        best = score;
        choice = candidate;
      }
    }
    if ( choice.m_body )
    {
      m_selected = choice;
      m_occluded = 0.F;
    }
  }

  auto Targeting::update( const View& view, glm::vec2 mouseDelta, float dt )
      -> void
  {
    if ( !m_selected.m_body )
      return;
    if ( !target() || glm::distance( m_selected.m_body->position(),
                                     view.m_player.position() ) > 20.F )
    {
      clear();
      return;
    }
    m_occluded = visible( view, *m_selected.m_body ) ? 0.F : m_occluded + dt;
    if ( m_occluded > .55F )
    {
      clear();
      return;
    }

    // One switch per deliberate flick. Slow drift decays; a long sweep
    // must settle before another switch is accepted.
    if ( m_settle > 0.F )
    {
      m_settle = glm::length( mouseDelta ) > 3.F ? .12F : m_settle - dt;
      return;
    }
    m_motion = m_motion * std::exp( -dt / .1F ) + mouseDelta;
    if ( glm::length( m_motion ) >= 82.F )
    {
      switchTarget( view, m_motion );
      m_motion = {};
      m_settle = .12F;
    }
  }

  auto Targeting::marker( const engine::game::Camera& camera,
                          float aspect ) const -> std::optional< glm::vec2 >
  {
    if ( const auto* body = target() )
      return project( body->position(), camera, aspect );
    return {};
  }
}  // namespace chaingore
