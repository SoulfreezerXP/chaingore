#include "level_demo.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>

#include "boss.h"
#include "enemy.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "pickup.h"
#include "player.h"
#include "player_camera.h"
#include "player_controls.h"
#include "scenery.h"
#include "shambler.h"
#include "trigger_context.h"
#include "weapon.h"

namespace chaingore
{
  namespace
  {
    using namespace engine::game;
    using engine::game::AssetManagerInterface;

    auto addLighting( Level& level, EntityId player ) -> void
    {
      auto light = std::make_unique< Light >(
          LightSettings{ .m_type = LightType::Point,
                         .m_color = { 1.F, .84F, .66F },
                         .m_intensity = 1.24F,
                         .m_radius = 2.85F },
          TransformState{}, UpdatePolicy::Never );
      const auto lamp = light->id();
      level.add( std::move( light ) );
      level.addChild( player, lamp, { .m_position = { -.68F, 1.16F, .36F } } );
      level.add( std::make_unique< Light >(
          LightSettings{ .m_type = LightType::Ambient,
                         .m_color = { .60F, .66F, .86F },
                         .m_intensity = .54F },
          TransformState{}, UpdatePolicy::Never ) );
      level.add( std::make_unique< Light >(
          LightSettings{ .m_type = LightType::Directional,
                         .m_color = { .69F, .8F, 1.F },
                         .m_intensity = .65F },
          TransformState{ .m_rotation =
                              glm::angleAxis( -.42F, glm::vec3{ 0, 1, 0 } ) *
                              glm::angleAxis( 1.53F, glm::vec3{ 1, 0, 0 } ) },
          UpdatePolicy::Never ) );
    }
  }  // namespace

  DemoLevel::DemoLevel( AssetManagerInterface& assets, Remains lost )
      : m_effects{ assets }, m_trees{ assets, m_contexts, m_feedback }
  {
    Level level;

    const auto saw = assets.loadModel( "chainsaw" );
    auto player =
        std::make_unique< Player >( assets.loadModel( "player" ), spawnPoint,
                                    m_input, m_contexts, m_feedback );
    m_player = player.get();
    level.add( std::move( player ) );
    const auto id = m_player->id();
    addLighting( level, id );
    const auto centre = level.state( id ).m_transform.m_position;
    m_camera.m_playerHeight = 2.F * centre.y;
    m_camera.m_yaw = std::numbers::pi_v< float > * .5F - .28F;
    for ( const auto view :
          { View::Close, View::Perspective, View::Telephoto, View::Isometric } )
    {
      auto camera =
          std::make_unique< PlayerCamera >( id, centre, view, m_camera );
      m_views.at( std::to_underlying( view ) ) = camera.get();
      level.add( std::move( camera ) );
    }

    m_use.m_actor = id;
    auto pickup = std::make_unique< WeaponEntity >(
        saw, Weapon::Saw, m_contexts, m_feedback, sawPosition, &m_use );
    m_saw = pickup.get();
    level.add( std::move( pickup ) );
    if ( lost.m_gore )
    {
      lost.m_position.y = .17F;
      auto drop =
          std::make_unique< Pickup >( assets.loadModel( "gore-fragment" ),
                                      lost.m_position, m_use, m_contexts,
                                      Reward{ .m_gore = lost.m_gore,
                                              .m_recovered = true,
                                              .m_origin = lost.m_position } );
      m_remains = drop.get();
      level.add( std::move( drop ) );
    }
    const Encounter encounter{
        .m_contexts = m_contexts, .m_feedback = m_feedback, .m_player = id };
    const auto zombie = assets.loadModel( "shambler" );
    const auto patrol = [ & ]( glm::vec3 from, glm::vec3 to,
                               float pace ) -> void
    {
      auto actor = std::make_unique< Shambler >(
          zombie, encounter,
          Patrol{ .m_home = from, .m_end = to, .m_pace = pace } );
      m_enemies.push_back( actor.get() );
      level.add( std::move( actor ) );
    };
    patrol( { 149.3F, 0, 163 }, { 150.6F, 0, 170 }, 1.F );
    patrol( { 145.7F, 0, 137.6F }, { 149.4F, 0, 134.25F }, .86F );
    patrol( { 159.83F, 0, 163 }, { 155.1F, 0, 159 }, 1.09F );
    patrol( { 130, 0, 151.5F }, { 124.3F, 0, 149 }, .94F );
    patrol( { 133, 0, 139.55F }, { 138.9F, 0, 134.25F }, .81F );
    patrol( { 165, 0, 138 }, { 160.8F, 0, 142 }, 1.05F );
    auto boss =
        std::make_unique< Boss >( assets.loadModel( "butcher" ), encounter,
                                  Patrol{ .m_home = { 164.5F, 0, 150.25F },
                                          .m_end = { 171.F, 0, 149.25F } } );
    auto& butcher = *boss;
    m_boss = boss.get();
    m_enemies.push_back( m_boss );
    level.add( std::move( boss ) );
    auto weapon = std::make_unique< WeaponEntity >(
        assets.loadModel( "butcher-cleaver" ), Weapon::Cleaver, m_contexts,
        m_feedback );
    auto& cleaver = *weapon;
    level.add( std::move( weapon ) );
    butcher.equip( level, cleaver );
    m_fires = buildScenery( level, assets, m_trees, id, m_contexts, m_feedback,
                            m_camera );
    m_world.add( std::move( level ) );
    m_world.activateLevel( 0 );
  }

  auto DemoLevel::position() const -> glm::vec3
  {
    return m_world.activeLevel().state( m_player->id() ).m_transform.m_position;
  }
  auto DemoLevel::player() const -> const PlayerStatus&
  {
    return m_player->status();
  }
  auto DemoLevel::pickupReady() const -> bool
  {
    return m_saw->inReach( m_world.activeLevel() );
  }
  auto DemoLevel::canRecover() const -> bool
  {
    return m_remains && m_remains->inReach( m_world.activeLevel() );
  }
  auto DemoLevel::remains() const -> std::optional< glm::vec3 >
  {
    if ( !m_remains )
      return {};
    const auto& state = m_world.activeLevel().state( m_remains->id() );
    if ( !state.m_appearance.m_visible )
      return {};
    return state.m_transform.m_position;
  }
  auto DemoLevel::heading() const -> float
  {
    const auto facing =
        m_world.activeLevel().state( m_player->id() ).m_transform.m_rotation *
        glm::vec3{ 0, 0, 1 };
    return std::atan2( facing.x, -facing.z );
  }
  auto DemoLevel::bossHealth() const -> float
  {
    return m_boss->healthFraction();
  }
  auto DemoLevel::bossEngaged() const -> bool
  {
    return m_boss->engaged() || m_target == m_boss;
  }

  auto DemoLevel::project( glm::vec3 point ) const -> std::optional< glm::vec2 >
  {
    const auto* camera = m_views.at( std::to_underlying( m_camera.m_view ) );
    const auto& pose = m_world.activeLevel().state( camera->id() ).m_transform;
    return camera->project( pose, point, m_aspect );
  }

  auto DemoLevel::focusTarget() const -> EntityId
  {
    return m_target && m_target->health() ? m_target->id() : EntityId{};
  }

  auto DemoLevel::focusPoint() const -> std::optional< glm::vec2 >
  {
    if ( const auto target = focusTarget() )
      return project(
          m_world.activeLevel().state( target ).m_transform.m_position );
    return {};
  }

  auto DemoLevel::focus( const PlayerInput& input, float dt ) -> void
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

  auto DemoLevel::viewProjection() const -> glm::mat4
  {
    const auto* camera = m_views.at( std::to_underlying( m_camera.m_view ) );
    const auto& pose = m_world.activeLevel().state( camera->id() ).m_transform;
    return camera->viewProjection( pose, m_aspect );
  }

  auto DemoLevel::update( double dt, const PlayerInput& input, float aspect )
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
    if ( m_player->pickup() == m_saw->id() )
      m_player->equip( level, *m_saw );
    const auto here = position();
    for ( auto& fire : m_fires ) fire.update( level, here, dt );
    m_effects.update( level, *this, m_saw->id(), static_cast< float >( dt ) );
  }

  auto DemoLevel::draw( DrawInterface& renderer ) const -> void
  {
    m_world.draw( renderer, viewProjection() );
    m_effects.draw( renderer );
  }
}  // namespace chaingore
