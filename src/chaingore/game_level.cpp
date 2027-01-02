#include "game_level.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "boss.h"
#include "enemy.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "level_builder.h"
#include "level_definition.h"
#include "pickup.h"
#include "player.h"
#include "player_camera.h"
#include "player_controls.h"
#include "scenery.h"
#include "trigger_context.h"
#include "weapon.h"

namespace chaingore
{
  using namespace engine::game;

  GameLevel::GameLevel( AssetManagerInterface& assets,
                        const LevelDefinition& definition, Remains lost )
      : m_mapCentre{ definition.m_mapCentre },
        m_mapWidth{ definition.m_mapWidth },
        m_effects{ assets },
        m_trees{ assets, m_contexts, m_feedback }
  {
    Level level;
    LevelBuilder{ *this, level, assets }.build( definition, lost );
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
  }

  auto GameLevel::objectIds( std::string_view name ) const
      -> std::span< const EntityId >
  {
    const auto found = m_objectIds.find( name );
    if ( found == m_objectIds.end() )
      return {};
    return found->second;
  }

  // Debug lookup only. Store the name once, even for thousands of copies.
  auto GameLevel::objectName( EntityId id ) const -> std::string_view
  {
    for ( const auto& [ name, ids ] : m_objectIds )
      if ( std::ranges::contains( ids, id ) )
        return name;
    return {};
  }

  auto GameLevel::position() const -> glm::vec3
  {
    return m_world.activeLevel().state( m_player->id() ).m_transform.m_position;
  }
  auto GameLevel::player() const -> const PlayerStatus&
  {
    return m_player->status();
  }
  auto GameLevel::pickupReady() const -> bool
  {
    return m_saw && m_saw->inReach( m_world.activeLevel() );
  }
  auto GameLevel::canRecover() const -> bool
  {
    return m_remains && m_remains->inReach( m_world.activeLevel() );
  }
  auto GameLevel::remains() const -> std::optional< glm::vec3 >
  {
    if ( !m_remains )
      return {};
    const auto& state = m_world.activeLevel().state( m_remains->id() );
    if ( !state.m_appearance.m_visible )
      return {};
    return state.m_transform.m_position;
  }
  auto GameLevel::heading() const -> float
  {
    const auto facing =
        m_world.activeLevel().state( m_player->id() ).m_transform.m_rotation *
        glm::vec3{ 0, 0, 1 };
    return std::atan2( facing.x, -facing.z );
  }
  auto GameLevel::bossHealth() const -> float
  {
    if ( m_bosses.empty() )
      return 0.F;
    float total{};
    for ( const auto* boss : m_bosses ) total += boss->healthFraction();
    return total / static_cast< float >( m_bosses.size() );
  }
  auto GameLevel::bossEngaged() const -> bool
  {
    return std::ranges::any_of(
        m_bosses,
        [ this ]( const Boss* boss ) -> bool
        {
          return boss->healthFraction() > 0.F &&
                 ( boss->engaged() || m_target == boss );
        } );
  }

  auto GameLevel::project( glm::vec3 point ) const -> std::optional< glm::vec2 >
  {
    const auto* camera = m_views.at( std::to_underlying( m_camera.m_view ) );
    const auto& pose = m_world.activeLevel().state( camera->id() ).m_transform;
    return camera->project( pose, point, m_aspect );
  }

  auto GameLevel::focusTarget() const -> EntityId
  {
    return m_target && m_target->health() ? m_target->id() : EntityId{};
  }

  auto GameLevel::focusPoint() const -> std::optional< glm::vec2 >
  {
    if ( const auto target = focusTarget() )
      return project(
          m_world.activeLevel().state( target ).m_transform.m_position );
    return {};
  }

  auto GameLevel::focus( const PlayerInput& input, float dt ) -> void
  {
    constexpr float focusRange = 20.F;
    constexpr glm::vec3 eyeOffset{ 0, .4F, 0 };
    const auto& level = m_world.activeLevel();
    const auto here = position();
    if ( input.m_view == View::Isometric || input.m_view == View::Telephoto )
    {
      m_target = nullptr;
      return;
    }
    if ( m_target )
    {
      const auto target = m_target->id();
      m_occluded = level.hasLineOfSight( m_player->id(), target, eyeOffset )
                       ? 0.F
                       : m_occluded + dt;
      if ( input.m_focus || !m_target->health() || m_occluded > .55F ||
           glm::distance( here, level.state( target ).m_transform.m_position ) >
               focusRange )
      {
        m_target = nullptr;
        return;
      }
    }
    const bool switching = m_target && input.m_flick != glm::vec2{};
    if ( !switching && !input.m_focus )
      return;
    const auto origin = focusPoint().value_or( glm::vec2{ .5F } );
    float best = 100.F;
    const Enemy* chosen = nullptr;
    for ( const auto* enemy : m_enemies )
    {
      if ( enemy == m_target || !enemy->health() )
        continue;
      const auto& body = level.state( enemy->id() );
      const auto centre = body.m_transform.m_position;
      const float range = glm::distance( here, centre );
      if ( range > focusRange )
        continue;
      auto point = project( centre );
      if ( !point )
        point = project(
            centre -
            glm::vec3{ 0, .4F * level.dimensions( enemy->id() ).y, 0 } );
      if ( !point )
        continue;
      const auto delta = ( *point - origin ) * glm::vec2{ m_aspect, 1 };
      float score =
          12.F * std::abs( delta.x ) + 2.F * std::abs( delta.y ) + .24F * range;
      if ( switching )
      {
        const float gap = glm::length( delta );
        const float along = glm::dot( input.m_flick, delta );
        if ( gap < .012F || along < .56F * gap )
          continue;
        score = gap + .6F * ( 1.F - along / gap ) + .013F * range;
      }
      if ( score < best &&
           level.hasLineOfSight( m_player->id(), enemy->id(), eyeOffset ) )
      {
        best = score;
        chosen = enemy;
      }
    }
    if ( chosen )
    {
      m_target = chosen;
      m_occluded = 0.F;
    }
  }

  auto GameLevel::viewProjection() const -> glm::mat4
  {
    const auto* camera = m_views.at( std::to_underlying( m_camera.m_view ) );
    const auto& pose = m_world.activeLevel().state( camera->id() ).m_transform;
    return camera->viewProjection( pose, m_aspect );
  }

  auto GameLevel::update( double dt, const PlayerInput& input, float aspect )
      -> void
  {
    m_aspect = aspect;
    m_feedback.clear();
    m_input = input;
    m_use.m_target = {};
    if ( input.m_interact && player().m_health )
    {
      if ( canRecover() )
        m_use.m_target = m_remains->id();
      else if ( pickupReady() )
        m_use.m_target = m_saw->id();
      if ( m_use.m_target )
        m_input.m_toggleSaw = false;
    }
    focus( input, static_cast< float >( dt ) );
    m_camera = { .m_view = input.m_view,
                 .m_yaw = input.m_yaw,
                 .m_pitch = input.m_pitch,
                 .m_playerHeight = m_camera.m_playerHeight,
                 .m_fadeRoofs = m_camera.m_fadeRoofs != input.m_toggleRoofs };
    if ( m_target )
    {
      const auto delta =
          m_world.activeLevel().state( m_target->id() ).m_transform.m_position -
          position();
      constexpr auto turn = 2.F * std::numbers::pi_v< float >;
      auto aim = std::remainder( std::atan2( -delta.x, -delta.z ) - input.m_yaw,
                                 turn );
      const float limit = 6.8F * static_cast< float >( dt );
      m_camera.m_yaw = std::remainder(
          input.m_yaw + std::clamp( aim, -limit, limit ), turn );
      m_camera.m_focusDistance = std::hypot( delta.x, delta.z );
      m_camera.m_focusHeight = delta.y;
      m_input.m_locked = true;
      m_input.m_yaw = m_camera.m_yaw;
      m_input.m_freeTurn = false;
    }
    m_world.update( dt, viewProjection() );
    m_contexts.finishTick();
    auto& level = m_world.activeLevel();
    m_trees.addFallenWood( level );
    if ( m_saw && m_player->pickup() == m_saw->id() )
      m_player->equip( level, *m_saw );
    const auto here = position();
    for ( auto& fire : m_fires ) fire.update( level, here, dt );
    m_effects.update( level, *this, m_saw ? m_saw->id() : EntityId{},
                      static_cast< float >( dt ) );
  }

  auto GameLevel::draw( DrawInterface& renderer ) const -> void
  {
    m_world.draw( renderer, viewProjection() );
    m_effects.draw( renderer );
  }
}  // namespace chaingore
