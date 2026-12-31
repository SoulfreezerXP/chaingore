#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

#include "chaingore/boss.h"
#include "chaingore/breakable.h"
#include "chaingore/combat.h"
#include "chaingore/enemy.h"
#include "chaingore/level_demo.h"
#include "chaingore/pickup.h"
#include "chaingore/player.h"
#include "chaingore/player_camera.h"
#include "chaingore/player_controls.h"
#include "chaingore/raven.h"
#include "chaingore/roof.h"
#include "chaingore/scenery.h"
#include "chaingore/shambler.h"
#include "chaingore/trigger_context_registry.h"
#include "chaingore/wall.h"
#include "engine/game/event.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/scene_renderer.h"
#include "engine/tools/asset_manager.h"
#include "engine/tools/event_queue.h"

namespace
{
  using namespace chaingore;
  using namespace engine::game_ext;
  using engine::tools::AssetManager;
  constexpr double dt = .02;

  auto check( bool ok, const char* message ) -> void
  {
    if ( !ok )
      throw std::runtime_error( message );
  }

  auto contexts() -> void
  {
    TriggerContextRegistry registry;
    const auto id =
        registry.registerContext( Attack{ .m_weapon = Weapon::Hand,
                                          .m_damage = 10,
                                          .m_impulse = 80,
                                          .m_direction = { 0, 0, 1 } } );
    check( registry.claimHit( id, 1 ) && registry.claimHit( id, 2 ),
           "one swing must be able to hit two targets" );
    registry.finishTick();
    check( !registry.claimHit( id, 1 ), "repeat across frames" );
    registry.release( id );
    check( std::get< Attack >( registry.getContext( id ) ).m_damage == 10,
           "expired before delivery" );
    registry.finishTick();
    bool expired = false;
    try
    {
      static_cast< void >( registry.getContext( id ) );
    }
    catch ( const std::out_of_range& )
    {
      expired = true;
    }
    check( expired && registry.registerContext( PickUpSaw{} ) != id,
           "stale context reused" );
  }

  auto controls() -> void
  {
    using namespace engine::game;
    using Button = GamepadState::Button;
    PlayerControls controls;
    engine::tools::EventQueue events;
    const auto read = [ & ]() -> PlayerInput
    {
      events.swapQueues();
      return controls.read( events, dt, true );
    };
    events.push( { .m_type = EventType::MouseMotion,
                   .m_deltaX = -190,
                   .m_deltaY = -557 } );
    events.swapQueues();
    const auto loading = controls.read( events, dt, false );
    check( loading.m_view == View::Perspective &&
               std::abs( loading.m_yaw - 1.29079633F ) < .00001F &&
               std::abs( loading.m_pitch - .61547971F ) < .00001F &&
               !loading.m_cycle,
           "pointer capture during loading moved camera" );
    events.push( { .m_type = EventType::MouseMotion, .m_deltaX = 50 } );
    for ( int tick = 1; tick <= 5; ++tick )
      check( std::abs( read().m_yaw - loading.m_yaw +
                       .01F * static_cast< float >( tick ) ) < .00001F,
             "mouse travel was not spread over five ticks" );
    const auto overview = read();
    events.push( { .m_key = Key::G, .m_action = KeyAction::Pressed } );
    check( read().m_pitch == .23F, "close camera pitch" );
    events.push( { .m_key = Key::B, .m_action = KeyAction::Pressed } );
    check( read().m_yaw == overview.m_yaw, "lost overview orbit" );
    events.push( { .m_key = Key::N, .m_action = KeyAction::Pressed } );
    check( std::abs( read().m_yaw - .78539816F ) < .00001F,
           "isometric view did not reset its orbit" );
    events.push( { .m_key = Key::B, .m_action = KeyAction::Pressed } );
    events.push( { .m_key = Key::Space, .m_action = KeyAction::Pressed } );
    check( !read().m_dodge, "dodge before release" );
    events.push( { .m_key = Key::Space, .m_action = KeyAction::Released } );
    check( read().m_dodge && !read().m_dodge, "tap should dodge exactly once" );
    events.push( { .m_key = Key::Space, .m_action = KeyAction::Pressed } );
    for ( int i = 0; i < 13; ++i ) static_cast< void >( read() );
    check( read().m_sprint, "held space did not sprint" );
    events.push( { .m_key = Key::Space, .m_action = KeyAction::Released } );
    check( !read().m_dodge, "sprint release caused an unwanted dodge" );
    events.push( { .m_key = Key::R, .m_action = KeyAction::Pressed } );
    const auto run = read();
    check( run.m_sprint && !run.m_toggleSaw, "R should sprint" );
    events.push( { .m_key = Key::R, .m_action = KeyAction::Released } );
    events.push( { .m_key = Key::D, .m_action = KeyAction::Pressed } );
    events.push( { .m_key = Key::Space, .m_action = KeyAction::Pressed } );
    static_cast< void >( read() );
    events.push( { .m_key = Key::D, .m_action = KeyAction::Released } );
    events.push( { .m_key = Key::Space, .m_action = KeyAction::Released } );
    const auto roll = read();
    check( roll.m_dodge && roll.m_movement.x > .99F,
           "direction lost on release" );
    events.push( { .m_type = EventType::MouseMotion, .m_deltaX = 55 } );
    check( read().m_cycle == 0, "minor mouse motion switched focus" );
    events.push( { .m_type = EventType::MouseMotion, .m_deltaX = 55 } );
    check( read().m_cycle == 1, "mouse flick lost between ticks" );
    events.push( { .m_type = EventType::MouseMotion, .m_deltaX = 96 } );
    check( read().m_cycle == 0, "same flick switched focus twice" );
    GamepadState pad{ .m_connected = true, .m_leftStick = { 0, -1 } };
    pad.m_buttons.set( static_cast< std::size_t >( Button::RightStick ) );
    pad.m_rightTrigger = .8F;
    events.push( { .m_type = EventType::Gamepad, .m_gamepad = pad } );
    const auto charge = read();
    check( charge.m_focus && charge.m_movement.y > .99F &&
               charge.m_attack == Cut::Heavy && charge.m_charge,
           "gamepad controls" );
    events.push( { .m_type = EventType::Gamepad, .m_gamepad = pad } );
    const auto held = read();
    check( !held.m_focus && held.m_charge && held.m_attack == Cut::None,
           "repeated trigger edge" );
    events.push( { .m_key = Key::ReleaseAll } );
    check( !read().m_charge, "focus loss left trigger down" );
    const auto sample = [ & ]() -> PlayerInput
    {
      events.push( { .m_type = EventType::Gamepad, .m_gamepad = pad } );
      return read();
    };
    const auto suspended = sample();
    check( !suspended.m_charge && suspended.m_movement.y == 0.F,
           "held controls rearmed before release" );
    pad.m_leftStick = {};
    pad.m_buttons.reset();
    pad.m_rightTrigger = .09F;
    static_cast< void >( sample() );
    pad.m_rightTrigger = .21F;
    check( !sample().m_charge, "early trigger activation" );
    pad.m_rightTrigger = .22F;
    check( sample().m_attack == Cut::Heavy, "missed trigger threshold" );
    pad.m_rightTrigger = .10F;
    check( sample().m_charge, "trigger hysteresis" );
    pad.m_buttons.set( static_cast< std::size_t >( Button::LeftStick ) );
    check( !sample().m_sprint, "sprinted on centred stick" );
    pad.m_leftStick.y = -.8F;
    check( sample().m_sprint, "lost L3 click before forward motion" );
    pad.m_leftStick.y = -.18F;
    check( !sample().m_sprint, "sprint survived return to dead zone" );
    pad.m_buttons.reset();
    pad.m_rightTrigger = 0.F;
    pad.m_buttons.set( static_cast< std::size_t >( Button::RightShoulder ) );
    pad.m_buttons.set( static_cast< std::size_t >( Button::East ) );
    for ( int i = 0; i < 13; ++i ) static_cast< void >( sample() );
    const auto sprint = sample();
    check( sprint.m_sprint && sprint.m_repeatLight, "sprint suppressed saw" );
  }

  class Duel
  {
  public:
    explicit Duel( AssetManager& assets )
    {
      EntityState ground;
      ground.m_transform.m_position.y = -.5F;
      ground.m_geometry.m_collisionMesh.push_back(
          { .m_dimensions = { 20, 1, 20 } } );
      m_level.add( std::make_unique< Entity >( std::move( ground ) ) );
      const auto saw = assets.loadModel( "chainsaw" );
      auto hero = std::make_unique< Player >( assets.loadModel( "player" ), saw,
                                              glm::vec3{}, m_input, m_contexts,
                                              m_feedback );
      m_player = hero.get();
      m_level.add( std::move( hero ) );
      m_use.m_actor = m_player->id();
      auto pickup = std::make_unique< Pickup >(
          saw, glm::vec3{ .5F, .16F, 0 }, m_use, m_contexts, PickUpSaw{} );
      m_use.m_target = pickup->id();
      m_level.add( std::move( pickup ) );
    }
    auto tick( PlayerInput input = {} ) -> void
    {
      m_input = input;
      m_feedback.clear();
      m_level.update( dt );
      m_contexts.finishTick();
      m_use.m_target = {};
    }
    auto equip() -> void
    {
      for ( int i = 0; i < 30; ++i ) tick();
      check(
          status().m_equipped && state().m_geometry.m_attachments.size() == 1,
          "pickup and draw" );
    }
    auto encounter() -> Encounter
    {
      return { .m_contexts = m_contexts,
               .m_feedback = m_feedback,
               .m_player = m_player->id() };
    }
    auto level() -> Level&
    {
      return m_level;
    }
    auto status() const -> const PlayerStatus&
    {
      return m_player->status();
    }
    auto state() const -> const EntityState&
    {
      return m_level.state( m_player->id() );
    }
    auto emitted( Effect effect ) const -> bool
    {
      return std::ranges::any_of( m_feedback,
                                  [ effect ]( const Cue& cue ) -> bool
                                  {
                                    return cue.m_effect == effect;
                                  } );
    }

  private:
    PlayerInput m_input;
    TriggerContextRegistry m_contexts;
    Feedback m_feedback;
    Interaction m_use;
    const Player* m_player{};
    Level m_level;
  };

  auto movement( AssetManager& assets ) -> void
  {
    Duel game{ assets }, control{ assets };
    game.equip();
    control.equip();
    const auto model = assets.loadModel( "player" );
    const auto leg = model->getBoneIdByName( "Thigh_L" );
    const auto jog = model->getAnimationIdByName( "Carry_Jog" );
    const auto swing = model->getAnimationIdByName( "Swing_Left_Right" );
    for ( int tick = 0; tick < 22; ++tick )
    {
      control.tick( { .m_movement = { 0, 1 } } );
      game.tick( { .m_movement = { 0, 1 },
                   .m_attack = tick == 0 ? Cut::Light : Cut::None } );
      const auto& state = game.state();
      const auto& animation = playback( state );
      const auto& saw = state.m_geometry.m_attachments.front();
      check( animation.m_clipIndex == jog &&
                 animation.m_pose.at( leg ).m_rotation ==
                     playback( control.state() ).m_pose.at( leg ).m_rotation,
             "swing changed the running stride" );
      check( animation.m_overlay
                 ? tick < 21 && animation.m_overlay->m_clipIndex == swing
                 : tick == 21,
             "light swing duration" );
      if ( tick == 0 )
        check( std::abs( state.m_physics.m_velocity.z + 2.2F ) < .001F &&
                   std::abs( playback( saw ).m_speed - .1F ) < .001F,
               "initial player or chain acceleration" );
      if ( tick == 9 )
        check(
            std::abs( state.m_physics.m_velocity.z + 4.6F ) < .001F &&
                std::abs( playback( saw ).m_speed - 1.F ) < .001F &&
                saw.m_local.m_position != control.state()
                                              .m_geometry.m_attachments.front()
                                              .m_local.m_position,
            "saw must follow the swing over a full-speed jog" );
    }
    game.tick( { .m_movement = { 0, -1 } } );
    check( game.state().m_physics.m_velocity.z > 2.19F &&
               std::abs( game.status().m_stamina - .915F ) < .001F,
           "turnaround momentum or light cut cost" );
    for ( const bool charged : { false, true } )
    {
      Duel heavy{ assets };
      heavy.equip();
      // At 50 Hz the tap lifts for 15 ticks, a full charge for 42.
      const int lift = charged ? 42 : 15;
      for ( int tick = 1; tick <= lift + 24; ++tick )
      {
        heavy.tick( { .m_movement = { 0, 1 },
                      .m_attack = tick == 1 ? Cut::Heavy : Cut::None,
                      .m_charge = charged } );
        int damage = 0;
        const auto& state = heavy.state();
        for ( const auto& shape : state.m_geometry.m_collisionMesh )
          if ( shape.m_contextId )
            damage =
                std::get< Attack >( heavy.encounter().m_contexts.getContext(
                                        shape.m_contextId ) )
                    .m_damage;
        const bool cutting = tick >= lift + 4 && tick <= lift + 13;
        check( damage == ( cutting ? ( charged ? 80 : 50 ) : 0 ) &&
                   std::abs( state.m_physics.m_velocity.z + 1.55F ) < .001F,
               "heavy attack charge, movement or active frames" );
      }
    }
    for ( const bool roll : { false, true } )
    {
      Duel evasion{ assets };
      evasion.equip();
      evasion.tick(
          { .m_movement = { 0, roll ? 1.F : 0.F }, .m_dodge = true } );
      for ( int i = 1; i < ( roll ? 34 : 20 ); ++i ) evasion.tick();
      check( std::abs( evasion.status().m_stamina - ( roll ? .80F : .87F ) ) <
                     .001F &&
                 std::abs( evasion.state().m_transform.m_position.z -
                           ( roll ? -3.25F : 1.65F ) ) < .001F,
             "evasion range or stamina" );
    }
  }

  auto evadeBetweenSwings( AssetManager& assets ) -> void
  {
    using namespace engine::game;
    using Button = GamepadState::Button;
    for ( const bool gamepad : { false, true } )
    {
      Duel game{ assets };
      game.equip();
      PlayerControls controls;
      engine::tools::EventQueue events;
      GamepadState pad{ .m_connected = true, .m_leftStick = { 0, -1 } };
      pad.m_buttons.set( static_cast< std::size_t >( Button::RightShoulder ) );
      if ( !gamepad )
      {
        events.push( { .m_key = Key::W, .m_action = KeyAction::Pressed } );
        events.push(
            { .m_key = Key::MouseLeft, .m_action = KeyAction::Pressed } );
      }
      // A 60 ms tap straddles the end of the first swing (440 ms).
      for ( int tick = 0; tick <= 23; ++tick )
      {
        if ( gamepad )
        {
          pad.m_buttons.set( static_cast< std::size_t >( Button::East ),
                             tick >= 20 && tick < 23 );
          events.push( { .m_type = EventType::Gamepad, .m_gamepad = pad } );
        }
        else if ( tick == 20 || tick == 23 )
          events.push( { .m_key = Key::Space,
                         .m_action = tick == 20 ? KeyAction::Pressed
                                                : KeyAction::Released } );
        events.swapQueues();
        game.tick( controls.read( events, dt, true ) );
        if ( tick == 20 )
          check( game.status().m_cutting, "tap cancelled an active swing" );
      }
      const auto& overlay = playback( game.state() ).m_overlay;
      check( overlay && overlay->m_clipIndex ==
                            assets.loadModel( "player" )
                                ->getAnimationIdByName( "Carry_Roll" ),
             "automatic swing consumed roll input" );
    }
  }

  auto guard( AssetManager& assets ) -> void
  {
    for ( const int ticks : { 2, 3 } )
    {
      Duel game{ assets };
      game.equip();
      for ( int i = 1; i < ticks; ++i ) game.tick( { .m_guard = true } );
      EntityState blow;
      blow.m_transform.m_position = game.state().m_transform.m_position;
      const auto context = game.encounter().m_contexts.registerContext(
          Attack{ .m_weapon = Weapon::Hand,
                  .m_damage = 50,
                  .m_impulse = 128,
                  .m_direction = { 0, 0, 1 } } );
      blow.m_geometry.m_collisionMesh.push_back(
          { .m_contextId = context,
            .m_attributes = { false, false, false, true, false } } );
      game.level().add( std::make_unique< Entity >( std::move( blow ) ) );
      game.tick( { .m_guard = true } );
      check( game.status().m_health == ( ticks == 2 ? 50 : 100 ) &&
                 game.status().m_stamina == ( ticks == 2 ? 1.F : .625F ),
             "guard needs 60 ms and charges once per swing" );
      game.tick( { .m_attack = Cut::Light } );
      check( game.status().m_cutting, "guard impact prevented counterattack" );
    }
  }

  auto butcher( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    game.level().add( std::make_unique< Boss >(
        assets.loadModel( "butcher" ), assets.loadModel( "butcher-cleaver" ),
        game.encounter(),
        Patrol{ .m_home = { 0, 0, -2.45F }, .m_end = { 0, 0, 0 } } ) );
    int wounds = 0;
    int slams = 0;
    for ( int i = 0; i < 100; ++i )
    {
      game.tick();
      if ( game.emitted( Effect::Wound ) )
        ++wounds;
      if ( game.emitted( Effect::GroundImpact ) )
        ++slams;
    }
    check( slams == 1, "overhead cleaver should hit the ground once" );
    check( wounds == 1 && game.status().m_health == 20,
           "cleaver should land once across the active frames" );
    check( game.state().m_transform.m_position.z > 0, "cleaver knockback" );
    for ( int i = 0; i < 80; ++i )
    {
      game.tick();
      check( !game.emitted( Effect::GroundImpact ), "sweep hit the ground" );
    }
    check( game.status().m_health == 0, "follow-up sweep" );
  }

  auto victory( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    game.equip();
    auto boss = std::make_unique< Boss >(
        assets.loadModel( "butcher" ), assets.loadModel( "butcher-cleaver" ),
        game.encounter(),
        Patrol{ .m_home = { 0, 0, -1.7F }, .m_end = { 0, 0, 0 } } );
    const auto& enemy = *boss;
    game.level().add( std::move( boss ) );
    // Stay in close and track the opponent through the published transforms.
    for ( int tick = 0; tick < 800 && enemy.health() && game.status().m_health;
          ++tick )
    {
      const auto delta =
          game.level().state( enemy.id() ).m_transform.m_position -
          game.state().m_transform.m_position;
      game.tick( { .m_movement = { 0, 1 },
                   .m_yaw = std::atan2( -delta.x, -delta.z ),
                   .m_attack = Cut::Light } );
    }
    check( !enemy.health() && game.status().m_health, "close-range saw duel" );
    game.tick();
    check( game.status().m_gore == 500, "boss reward not delivered" );
    for ( int tick = 0; tick < 240; ++tick ) game.tick();
    const auto& corpse = game.level().state( enemy.id() );
    check( !corpse.m_appearance.m_visible &&
               corpse.m_geometry.m_collisionMesh.empty() &&
               game.status().m_gore == 500,
           "corpse blocks movement or reward repeated" );
  }

  auto farmhouseRoof( AssetManager& assets ) -> void
  {
    CameraInput camera;
    Duel game{ assets };
    const auto visitor = game.encounter();
    auto roof = std::make_unique< Roof >(
        visitor.m_player, glm::vec3{ 0, 1, 0 }, glm::vec3{ 5, 3, 5 },
        std::vector< Roof::Panel >{}, camera );
    const auto roofId = roof->id();
    game.level().add( std::move( roof ) );
    auto raven = std::make_unique< Raven >(
        assets.loadModel( "raven" ), glm::vec3{ 0, 4.55F, 0 }, 0.F,
        visitor.m_player, visitor.m_feedback );
    const auto bird = raven->id();
    game.level().add( std::move( raven ) );
    game.tick();
    const auto& level = game.level();
    check( level.state( roofId ).m_appearance.m_opacity == 0.F,
           "roof did not hide in the contact tick" );
    const auto perch = level.state( bird ).m_transform.m_position.y;
    camera.m_fadeRoofs = false;
    game.tick();
    check( game.emitted( Effect::Ravens ) &&
               level.state( bird ).m_transform.m_position.y > perch,
           "approach failed to start raven flight" );
    for ( int i = 0; i < 20; i++ )
    {
      game.tick();
      check( !game.emitted( Effect::Ravens ), "repeated alarm after takeoff" );
    }
    check( level.state( roofId ).m_appearance.m_opacity == 1.F,
           "roof override ignored" );
  }

  auto turnToAttack( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    game.equip();
    const auto model = assets.loadModel( "shambler" );
    const auto swipe = model->getAnimationIdByName( "Swipe" );
    auto zombie = std::make_unique< Shambler >(
        model, game.encounter(),
        Patrol{ .m_home = { 0, 0, .95F }, .m_end = { 0, 0, 2 } } );
    const auto id = zombie->id();
    game.level().add( std::move( zombie ) );
    constexpr glm::vec3 forward{ 0, 0, 1 };
    for ( int tick = 0; tick < 80; ++tick )
    {
      game.tick();
      const auto& state = game.level().state( id );
      const auto previous =
          game.level().previousState( id ).m_transform.m_rotation * forward;
      const auto facing = state.m_transform.m_rotation * forward;
      check( glm::dot( previous, facing ) >= std::cos( 2.35 * dt ) - .00001,
             "enemy snapped towards a player behind its back" );
      if ( playback( state ).m_clipIndex == swipe )
      {
        check( facing.z < -.996F, "enemy attacked before turning around" );
        return;
      }
    }
    check( false, "enemy never finished turning" );
  }

  auto shambler( AssetManager& assets ) -> void
  {
    for ( int mode = 0; mode < 4; ++mode )
    {
      Duel game{ assets };
      game.equip();
      auto zombie = std::make_unique< Shambler >(
          assets.loadModel( "shambler" ), game.encounter(),
          Patrol{ .m_home = { 0, 0, -.87F }, .m_end = { 0, 0, 0 } } );
      const auto attacker = zombie->id();
      game.level().add( std::move( zombie ) );
      bool deflected{};
      for ( int i = 0; i < 50; ++i )
      {
        PlayerInput input;
        input.m_guard = mode == 1;
        input.m_dodge = mode == 2 && i == 19;
        if ( mode == 3 && i == 0 )
          input.m_attack = Cut::Light;
        game.tick( input );
        if ( mode == 1 &&
             game.level().state( attacker ).m_physics.m_velocity.z < -1.F )
          deflected = true;
      }
      if ( mode == 1 )
        check( deflected, "guard did not knock back the attacker" );
      check( game.status().m_health == ( mode ? 100 : 50 ),
             "swipe, guard, evade or interrupted attack" );
      if ( mode == 1 )
        check( game.status().m_stamina < .85F, "guard did not cost stamina" );
      if ( mode == 2 )
        check( game.state().m_transform.m_position.z > 1.F, "backstep" );
      if ( mode == 3 )
        check( game.status().m_gore == 25,
               "saw hit must award gore exactly once" );
      check( game.state().m_transform.m_position.y < 1.1F,
             "climbed a shambler" );
    }
  }

  auto sawContact( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    game.equip();
    EntityState wall;
    wall.m_transform.m_position = { 0, 1.5F, -1.F };
    wall.m_geometry.m_collisionMesh.push_back(
        { .m_dimensions = { 5.F, 3.F, .2F } } );
    game.level().add( std::make_unique< Entity >( std::move( wall ) ) );
    int impacts = 0;
    for ( int tick = 0; tick < 75; ++tick )
    {
      game.tick( { .m_attack = tick == 10 ? Cut::Light : Cut::None } );
      if ( game.emitted( Effect::Impact ) )
      {
        check( tick >= 10 && playback( game.state() ).m_overlay,
               "inactive blade caused an impact" );
        ++impacts;
      }
    }
    check( impacts == 1, "saw should spark once per swing on a solid wall" );
  }

  auto animatedDimensions( AssetManager& assets ) -> void
  {
    const auto model = assets.loadModel( "player" );
    const auto walk = model->getAnimationIdByName( "Walk_Loop" );
    Level level;
    auto actor = std::make_unique< ModelEntity >(
        model, TransformState{}, AnimationState{ .m_clipIndex = walk } );
    const auto id = actor->id();
    level.add( std::move( actor ) );
    const auto before = level.dimensions( id );
    level.update( .16 );
    const auto& state = level.state( id );
    const auto after = level.dimensions( id );
    check( before != after && after == level.dimensions( id ) &&
               state.m_geometry.m_dimensions == model->naturalDimensions() &&
               after == currentDimensions( *model, renderState( state ) ) &&
               before == currentDimensions(
                             *model, renderState( level.previousState( id ) ) ),
           "wrong pose used for lazy dimensions" );
  }

  auto stackedCrates( AssetManager& assets ) -> void
  {
    const auto model = assets.loadModel( "packing-case.uv-1m" );
    const float height = model->naturalDimensions().y;
    for ( const bool cutBase : { false, true } )
    {
      Duel game{ assets };
      game.equip();
      const auto battle = game.encounter();
      auto& level = game.level();
      const auto crate = [ & ]( float y, float mass ) -> EntityId
      {
        auto state = ModelEntity::initialState( *model );
        state.m_transform.m_position = { 0, y, -1.F };
        state.m_physics.m_mass = mass;
        Entity::setAllCollisionShapesAttribute(
            state, CollisionShapeAttribute::Walkable, false );
        auto body = std::make_unique< Breakable >(
            model, std::move( state ), Breakable::Kind::Planks,
            battle.m_contexts, battle.m_feedback );
        const auto id = body->id();
        level.add( std::move( body ) );
        return id;
      };
      const auto base = crate( .5F * height, 0.F );
      const auto top = crate( 1.5F * height, 10.F );
      check( level.state( base ).m_updatePolicy == UpdatePolicy::Never &&
                 level.state( top ).m_updatePolicy == UpdatePolicy::Near,
             "crate simulation ignored mass" );
      for ( int i = 0; i < 30; ++i ) game.tick();
      check( std::abs( level.state( top ).m_transform.m_position.y -
                       1.5F * height ) < .001F,
             "upper crate lost support" );
      if ( !cutBase )
      {
        game.tick( { .m_attack = Cut::Light } );
        for ( int i = 0; i < 25; ++i ) game.tick();
        check( level.state( base ).m_appearance.m_visible &&
                   !level.state( top ).m_appearance.m_visible,
               "light swing must break the upper crate alone" );
        check( level.state( top ).m_physics.m_velocity == glm::vec3{},
               "destroyed crate kept falling" );
        continue;
      }

      // The blade must leave before the upper crate falls into its path.
      EntityState blade;
      blade.m_transform = level.state( base ).m_transform;
      blade.m_transform.m_position.x = -1.F;
      blade.m_physics.m_mass = 1.F;
      blade.m_physics.m_gravityEnabled = false;
      blade.m_physics.m_velocity.x = 2.F / static_cast< float >( dt );
      blade.m_geometry.m_collisionMesh.push_back(
          { .m_dimensions = glm::vec3{ .1F } } );
      Entity::setAllCollisionShapesAttribute(
          blade, CollisionShapeAttribute::Solid, false );
      Entity::setCollisionShapeAttribute(
          blade, 0, CollisionShapeAttribute::Hitbox, true );
      Entity::setCollisionShapeContext(
          blade, 0,
          battle.m_contexts.registerContext(
              Attack{ .m_weapon = Weapon::Saw,
                      .m_damage = 20,
                      .m_impulse = 0,
                      .m_direction = { 0, 0, -1 } } ) );
      level.add( std::make_unique< Entity >( std::move( blade ) ) );
      game.tick();
      check( level.state( base ).m_updatePolicy == UpdatePolicy::Near &&
                 level.state( base ).m_appearance.m_visible,
             "base crate must wake on the hit and break on the next update" );
      game.tick();
      check( !level.state( base ).m_appearance.m_visible &&
                 level.state( base ).m_updatePolicy == UpdatePolicy::Never &&
                 level.state( top ).m_physics.m_velocity.y < 0.F,
             "upper crate did not fall after losing support" );
      for ( int i = 0; i < 35; ++i ) game.tick();
      const auto& landed = level.state( top );
      check( landed.m_appearance.m_visible &&
                 std::abs( landed.m_transform.m_position.y - .5F * height ) <
                     .001F &&
                 std::abs( landed.m_physics.m_velocity.y ) < .001F,
             "upper crate did not land intact" );
    }
  }

  auto props( AssetManager& assets ) -> void
  {
    using Kind = Breakable::Kind;
    const auto cut = [ &assets ]( const char* name, Kind kind, float base,
                                  Effect expected ) -> void
    {
      Duel game{ assets };
      game.equip();
      const auto model = assets.loadModel( name );
      auto state = ModelEntity::initialState( *model );
      state.m_transform.m_position = {
          0, base + .5F * state.m_geometry.m_dimensions.y, -1.F };
      Entity::setAllCollisionShapesAttribute(
          state, CollisionShapeAttribute::Walkable, false );
      const auto battle = game.encounter();
      auto prop =
          std::make_unique< Breakable >( model, std::move( state ), kind,
                                         battle.m_contexts, battle.m_feedback );
      const auto id = prop->id();
      game.level().add( std::move( prop ) );
      int hits = 0;
      for ( int i = 0; i < 80; ++i )
      {
        game.tick(
            { .m_attack = !i ? Cut::Heavy : Cut::None, .m_charge = i < 25 } );
        if ( game.emitted( expected ) )
          ++hits;
      }
      const auto& result = game.level().state( id );
      check( hits == 1 && !result.m_appearance.m_visible &&
                 result.m_geometry.m_collisionMesh.empty(),
             name );
    };
    cut( "glass-pane", Kind::Glass, .85F, Effect::Glass );
    cut( "drum", Kind::Metal, 0, Effect::Metal );
    cut( "packing-case.uv-1m", Kind::Planks, 0, Effect::Wood );
  }

  auto timber( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    game.equip();
    const auto model = assets.loadModel( "elder" );
    auto tree = ModelEntity::initialState( *model );
    tree.m_transform.m_position = { 0, tree.m_geometry.m_dimensions.y * .5F,
                                    -1.F };
    Entity::setAllCollisionShapesAttribute(
        tree, CollisionShapeAttribute::Walkable, false );
    const auto battle = game.encounter();
    auto timber = std::make_unique< Breakable >(
        model, std::move( tree ), Breakable::Kind::Timber, battle.m_contexts,
        battle.m_feedback );
    const auto id = timber->id();
    game.level().add( std::move( timber ) );
    int cuts = 0, cracks = 0;
    for ( int i = 0; i < 120; ++i )
    {
      game.tick(
          { .m_attack = i == 0 ? Cut::Heavy : Cut::None, .m_charge = i < 40 } );
      if ( game.emitted( Effect::Wood ) )
        ++cuts;
      if ( game.emitted( Effect::Crash ) )
      {
        ++cracks;
        check( game.emitted( Effect::Wood ),
               "trunk must crack on the cutting stroke" );
      }
    }
    check( cuts == 1 && cracks == 1 &&
               game.level().state( id ).m_geometry.m_collisionMesh.empty(),
           "heavy saw attack failed to fell tree" );
  }

  auto breach( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    game.equip();
    auto encounter = game.encounter();
    auto wall = std::make_unique< Wall >(
        assets, TransformState{ .m_position = { 0, 1.5F, -1.F } },
        glm::vec3{ 5, 3, .24F }, "farmhouse", "wallpaper", encounter.m_contexts,
        encounter.m_feedback );
    const auto id = wall->id();
    game.level().add( std::move( wall ) );
    bool hit = false;
    for ( int tick = 0; tick < 45 && !hit; ++tick )
    {
      game.tick( { .m_attack = tick == 10 ? Cut::Light : Cut::None } );
      hit = game.emitted( Effect::Wood );
    }
    check(
        hit && game.level().state( id ).m_geometry.m_collisionMesh.size() == 1,
        "a wall hit must queue the opening without altering the resolved "
        "contact" );
    game.tick();
    const auto& level = game.level();
    const auto area = [ & ]() -> float
    {
      float total = 0.F;
      for ( const auto& piece : level.state( id ).m_geometry.m_collisionMesh )
        total += piece.m_dimensions.x * piece.m_dimensions.y;
      return total;
    };
    std::vector< glm::vec3 > chips;
    const auto collect = [ & ]() -> void
    {
      for ( const auto& cue : encounter.m_feedback )
      {
        if ( cue.m_effect != Effect::Splinter )
          continue;
        check( cue.m_amount == 1 &&
                   std::ranges::find( chips, cue.m_position ) == chips.end(),
               "wall emitted the same fragment twice" );
        for ( const auto& piece : level.state( id ).m_geometry.m_collisionMesh )
        {
          const auto offset = cue.m_position -
                              level.state( id ).m_transform.m_position -
                              piece.m_position;
          check(
              std::abs( offset.x ) >= piece.m_dimensions.x * .5F - .0001F ||
                  std::abs( offset.y ) >= piece.m_dimensions.y * .5F - .0001F,
              "wall emitted a fragment from an intact piece" );
        }
        chips.push_back( cue.m_position );
      }
    };
    float intact = area();
    collect();
    const auto initialChips = chips.size();
    check( game.emitted( Effect::Crash ) && intact < 15.F &&
               level.previousState( id ).m_geometry.m_collisionMesh.size() == 1,
           "wall must start breaking without changing the last snapshot" );
    const auto first = intact;
    for ( int tick = 0; tick < 15; ++tick )
    {
      game.tick();
      collect();
      const auto remaining = area();
      check( !game.emitted( Effect::Crash ) && remaining <= intact + .001F,
             "wall crash repeated or a piece grew back" );
      intact = remaining;
    }
    check( initialChips > 0 && chips.size() > initialChips &&
               std::abs( static_cast< float >( chips.size() ) * .04F -
                         ( 15.F - intact ) ) < .4F,
           "fragment density should follow the growing opening" );
    check( first > intact + 1.F && intact > 10.F,
           "break must spread from the blade and leave the rest of the wall "
           "intact" );
    float left = -2.5F;
    float right = 2.5F;
    for ( const auto& piece : level.state( id ).m_geometry.m_collisionMesh )
    {
      if ( piece.m_dimensions.y < 3.F )
        continue;
      if ( piece.m_position.x < 0 )
        left = piece.m_position.x + .5F * piece.m_dimensions.x;
      else
        right = piece.m_position.x - .5F * piece.m_dimensions.x;
    }
    check( right - left > 1.5F && right - left < 1.9F, "breach width" );
    const auto middle = .5F * ( left + right );
    for ( int i = 0; i < 60; ++i )
    {
      const auto dx = middle - game.state().m_transform.m_position.x;
      game.tick( { .m_movement = { std::clamp( dx * 3.F, -1.F, 1.F ), 1.F } } );
    }
    check( game.state().m_transform.m_position.z < -2.F,
           "blocked passage through cut" );
  }

  auto recovery( AssetManager& assets ) -> void
  {
    DemoLevel game{ assets,
                    Remains{ .m_position = spawnPoint, .m_gore = 125 } };
    check( !game.pickupReady(), "saw must be approached before pickup" );
    constexpr auto yaw = std::numbers::pi_v< float > * .5F - .28F;
    for ( int i = 0; i < 10; ++i )
      game.update( dt, { .m_movement = { 0, 1 }, .m_yaw = yaw } );
    check( game.pickupReady() && game.canRecover(), "recovery scene setup" );
    game.update( dt, { .m_interact = true } );
    check( game.player().m_gore == 125 && !game.remains() &&
               !game.player().m_hasSaw,
           "double interaction" );
    game.update( dt, { .m_interact = true } );
    for ( int i = 0; i < 30; ++i ) game.update( dt, { .m_yaw = yaw } );
    check( game.player().m_equipped, "farmhouse saw pickup" );
    for ( int i = 0; i < 90; ++i )
      game.update( dt, { .m_movement = { 0, 1 },
                         .m_yaw = -std::numbers::pi_v< float > * .5F } );
    game.update(
        dt, { .m_yaw = -std::numbers::pi_v< float > * .5F, .m_focus = true } );
    check( game.position().x > 146.F && game.focused() && game.focusPoint(),
           "leave through the door and focus the nearest visible enemy" );
  }
}  // namespace

auto main() -> int
{
  try
  {
    AssetManager assets{
        "assets", std::make_shared< engine::tools::ResourceReleaseQueue >() };
    contexts();
    controls();
    recovery( assets );
    props( assets );
    animatedDimensions( assets );
    stackedCrates( assets );
    butcher( assets );
    victory( assets );
    farmhouseRoof( assets );
    movement( assets );
    evadeBetweenSwings( assets );
    guard( assets );
    breach( assets );
    turnToAttack( assets );
    shambler( assets );
    timber( assets );
    sawContact( assets );
    std::cout << "ChainGore gameplay tests passed\n";
    return EXIT_SUCCESS;
  }
  catch ( const std::exception& error )
  {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
