#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <memory>
#include <numbers>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "chaingore/boss.h"
#include "chaingore/breakable.h"
#include "chaingore/combat.h"
#include "chaingore/enemy.h"
#include "chaingore/game_level.h"
#include "chaingore/level_definition.h"
#include "chaingore/level_loader.h"
#include "chaingore/pickup.h"
#include "chaingore/player.h"
#include "chaingore/player_camera.h"
#include "chaingore/player_controls.h"
#include "chaingore/raven.h"
#include "chaingore/roof.h"
#include "chaingore/scenery.h"
#include "chaingore/shambler.h"
#include "chaingore/soundscape.h"
#include "chaingore/start_screen.h"
#include "chaingore/trees.h"
#include "chaingore/trigger_context.h"
#include "chaingore/wall.h"
#include "chaingore/weapon.h"
#include "engine/game/asset_id.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/event.h"
#include "engine/game/level.h"
#include "engine/game/light.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/model_shape.h"
#include "engine/game/render_state.h"
#include "engine/game/sound_engine_interface.h"
#include "engine/tools/asset_manager.h"
#include "engine/tools/event_queue.h"

namespace
{
  using namespace chaingore;
  using namespace engine::game;
  using engine::tools::AssetManager;
  constexpr double dt = .02;

  auto check( bool ok, const char* message ) -> void
  {
    if ( !ok )
      throw std::runtime_error( message );
  }

  auto contexts() -> void
  {
    TriggerContexts registry;
    const auto id =
        registry.registerContext( Attack{ .m_weapon = Weapon::Hand,
                                          .m_damage = 10,
                                          .m_impulse = 80,
                                          .m_direction = { 0, 0, 1 } } );
    check( registry.claimTarget( id, 1 ) && registry.claimTarget( id, 2 ),
           "one swing must be able to hit two targets" );
    registry.finishTick();
    check( !registry.claimTarget( id, 1 ), "repeat across frames" );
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
    check( expired && registry.registerContext( PickUpWeapon{} ) != id,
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

  auto focusButton() -> void
  {
    PlayerControls controls;
    engine::tools::EventQueue events;
    const auto sample = [ & ]( double timeMs, bool pressed ) -> void
    {
      GamepadState pad{ .m_connected = true };
      pad.m_buttons.set(
          static_cast< std::size_t >( GamepadState::Button::RightStick ),
          pressed );
      events.push( { .m_type = EventType::Gamepad,
                     .m_gamepad = pad,
                     .m_timestampMs = timeMs } );
    };
    const auto focus = [ & ]() -> bool
    {
      events.swapQueues();
      return controls.read( events, dt, true ).m_focus;
    };

    sample( 100, true );
    check( focus(), "first R3 press was delayed" );
    sample( 110, false );
    sample( 115, true );
    check( !focus(), "R3 bounce toggled focus twice" );
    sample( 135, false );
    check( !focus(), "releasing R3 toggled focus" );
    sample( 168, true );
    check( !focus(), "R3 bounce across ticks toggled focus" );
    sample( 180, false );
    check( !focus(), "R3 release toggled focus" );
    sample( 220, true );
    sample( 226, false );
    check( focus() && !focus(), "short R3 tap after a stable release" );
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
      auto hero =
          std::make_unique< Player >( assets.loadModel( "player" ), glm::vec3{},
                                      m_input, m_contexts, m_feedback );
      m_player = hero.get();
      m_level.add( std::move( hero ) );
      m_use.m_actor = m_player->id();
      auto pickup = std::make_unique< WeaponEntity >(
          saw, Weapon::Saw, m_contexts, m_feedback, glm::vec3{ .5F, .16F, 0 },
          &m_use );
      m_saw = pickup.get();
      m_use.m_target = pickup->id();
      m_level.add( std::move( pickup ) );
    }
    auto tick( PlayerInput input = {} ) -> void
    {
      m_input = input;
      m_feedback.clear();
      m_level.update( dt );
      m_contexts.finishTick();
      if ( m_player->pickup() == m_saw->id() )
        m_player->equip( m_level, *m_saw );
      m_use.m_target = {};
    }
    auto equip() -> void
    {
      for ( int i = 0; i < 30; ++i ) tick();
      check( status().m_equipped &&
                 m_level.parentOf( m_saw->id() ) == m_player->id(),
             "pickup and draw" );
    }
    auto player() -> Player&
    {
      return *m_player;
    }
    auto saw() -> WeaponEntity&
    {
      return *m_saw;
    }
    auto tool() const -> const EntityState&
    {
      return m_level.state( m_saw->id() );
    }
    auto butcher( AssetManager& assets, glm::vec3 home ) -> Boss&
    {
      auto actor = std::make_unique< Boss >(
          assets.loadModel( "butcher" ), encounter(),
          Patrol{ .m_home = home, .m_end = { 0, 0, 0 } } );
      auto& boss = *actor;
      m_level.add( std::move( actor ) );
      auto weapon = std::make_unique< WeaponEntity >(
          assets.loadModel( "butcher-cleaver" ), Weapon::Cleaver, m_contexts,
          m_feedback );
      auto& axe = *weapon;
      m_level.add( std::move( weapon ) );
      boss.equip( m_level, axe );
      return boss;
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
    auto emitted( Effect effect, EntityId actor = {} ) const -> bool
    {
      return std::ranges::any_of( m_feedback,
                                  [ effect, actor ]( const Cue& cue ) -> bool
                                  {
                                    return cue.m_effect == effect &&
                                           ( !actor || cue.m_actor == actor );
                                  } );
    }

  private:
    PlayerInput m_input;
    TriggerContexts m_contexts;
    Feedback m_feedback;
    Interaction m_use;
    Player* m_player{};
    WeaponEntity* m_saw{};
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
      const auto& saw = game.tool();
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
        check( std::abs( state.m_physics.m_velocity.z + 4.6F ) < .001F &&
                   std::abs( playback( saw ).m_speed - 1.F ) < .001F &&
                   saw.m_transform.m_position !=
                       control.tool().m_transform.m_position,
               "saw must follow the swing over a full-speed jog" );
    }
    game.tick( { .m_movement = { 0, -1 } } );
    check( game.state().m_physics.m_velocity.z > 2.19F &&
               std::abs( game.status().m_stamina - 1.915F ) < .001F,
           "turnaround momentum or light cut cost" );
    for ( const bool charged : { false, true } )
    {
      Duel heavy{ assets }, stride{ assets };
      heavy.equip();
      stride.equip();
      // At 50 Hz the tap lifts for 15 ticks, a full charge for 42.
      const int lift = charged ? 42 : 15;
      for ( int tick = 1; tick <= lift + 24; ++tick )
      {
        heavy.tick( { .m_movement = { 0, 1 },
                      .m_attack = tick == 1 ? Cut::Heavy : Cut::None,
                      .m_charge = charged } );
        stride.tick( { .m_movement = { 0, 1 } } );
        int damage = 0;
        const auto& state = heavy.state();
        for ( const auto* name : { "Thigh_L", "Thigh_R", "Shin_L", "Shin_R",
                                   "Foot_L", "Foot_R" } )
        {
          const auto bone = model->getBoneIdByName( name );
          check( playback( state ).m_pose.at( bone ).m_rotation ==
                     playback( stride.state() ).m_pose.at( bone ).m_rotation,
                 "charging or releasing the heavy cut froze the gait" );
        }
        for ( const auto& shape : heavy.tool().m_geometry.m_collisionMesh )
          if ( shape.m_contextId )
            damage =
                std::get< Attack >( heavy.encounter().m_contexts.getContext(
                                        shape.m_contextId ) )
                    .m_damage;
        const bool cutting = tick >= lift + 4 && tick <= lift + 13;
        check( damage == ( cutting ? ( charged ? 80 : 50 ) : 0 ) &&
                   std::abs( state.m_physics.m_velocity.z +
                             std::min( 4.6F, 2.2F * static_cast< float >(
                                                        tick ) ) ) < .001F,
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
      check( std::abs( evasion.status().m_stamina - ( roll ? 1.80F : 1.87F ) ) <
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
                 game.status().m_stamina == ( ticks == 2 ? 2.F : 1.625F ),
             "guard needs 60 ms and charges once per swing" );
      game.tick( { .m_attack = Cut::Light } );
      check( game.status().m_cutting, "guard impact prevented counterattack" );
    }
  }

  auto equipment( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    const auto sawId = game.saw().id();
    game.equip();
    auto& player = game.player();
    auto& level = game.level();
    auto& boss = game.butcher( assets, { 0, 0, -6 } );
    const auto original = game.tool().m_transform;
    auto& axe = boss.dropWeapon( level );
    auto& saw = player.dropWeapon( level );
    check( saw.id() == sawId && game.tool().m_transform == original &&
               !level.parentOf( sawId ),
           "drop lost original weapon or moved its grip" );
    player.equip( level, axe );
    boss.equip( level, saw );
    for ( int tick = 0; tick < 30; ++tick ) game.tick();
    check( level.parentOf( sawId ) == boss.id() &&
               level.parentOf( axe.id() ) == player.id(),
           "weapon swap lost the parent" );
    game.tick( { .m_attack = Cut::Light } );
    const auto blade = axe.getCollisionShapeIdByName( "Blade" );
    const auto& edge =
        level.state( axe.id() ).m_geometry.m_collisionMesh.at( blade );
    check( edge.m_contextId && !hasCollisionShapeAttribute(
                                   edge, CollisionShapeAttribute::Solid ),
           "swapped blade was not active" );
    const auto attack = std::get< Attack >(
        game.encounter().m_contexts.getContext( edge.m_contextId ) );
    check(
        attack.m_weapon == Weapon::Cleaver && attack.m_attacker == player.id(),
        "wrong attacker after swapping" );
    const auto grip = level.state( axe.id() ).m_transform;
    auto& dropped = player.dropWeapon( level );
    check( level.state( dropped.id() ).m_transform == grip,
           "detach changed the world pose" );
    game.tick();
    const auto& falling = level.state( dropped.id() );
    check( falling.m_physics.m_velocity.y < 0 &&
               falling.m_geometry.m_collisionMesh[ blade ].m_contextId == 0 &&
               hasCollisionShapeAttribute(
                   falling.m_geometry.m_collisionMesh[ blade ],
                   CollisionShapeAttribute::Solid ),
           "dropped weapon should fall without an attack" );
    for ( int tick = 0; tick < 80; ++tick ) game.tick();
    const auto& landed = level.state( dropped.id() );
    check( landed.m_transform.m_position.y < grip.m_position.y &&
               std::abs( landed.m_physics.m_velocity.y ) < .001F,
           "dropped weapon did not land" );
    player.equip( level, dropped );
    game.tick();
    check( !hasCollisionShapeAttribute(
               level.state( axe.id() ).m_geometry.m_collisionMesh[ blade ],
               CollisionShapeAttribute::Solid ) &&
               level.state( axe.id() ).m_physics.m_velocity == glm::vec3{},
           "reattach retained free-body physics" );
  }

  auto simultaneousAttacks( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    game.equip();
    for ( int i = 0; i < 5; ++i ) game.tick( { .m_guard = true } );
    auto& contexts = game.encounter().m_contexts;
    const auto addHit = [ & ]( glm::vec3 target, Weapon kind,
                               glm::vec3 direction,
                               float size ) -> TriggerContextId
    {
      EntityState hit;
      hit.m_transform.m_position = target;
      auto context = contexts.registerContext( Attack{
          .m_weapon = kind, .m_damage = 20, .m_direction = direction } );
      hit.m_geometry.m_collisionMesh.push_back(
          { .m_dimensions = glm::vec3{ size },
            .m_contextId = context,
            .m_attributes = { false, false, false, true, false } } );
      game.level().add( std::make_unique< Entity >( std::move( hit ) ) );
      return context;
    };
    const auto& tool = game.tool();
    const auto tip = game.saw().getCollisionShapeIdByName( "Tip" );
    const auto point =
        worldOrientedBox( renderState( tool ),
                          tool.m_geometry.m_collisionMesh.at( tip ) )
            .m_center;
    auto forward = game.state().m_transform.m_rotation * glm::vec3{ 0, 0, 1 };
    const auto blade = addHit( point, Weapon::Cleaver, -forward, .28F );
    const auto foot = addHit( game.state().m_transform.m_position, Weapon::Hand,
                              forward, 1.F );
    game.tick( { .m_guard = true } );
    check(
        game.emitted( Effect::Block, game.player().id() ) &&
            game.emitted( Effect::Wound, game.player().id() ) &&
            game.status().m_health == 80 &&
            !contexts.claimTarget( blade, game.player().id() ) &&
            !contexts.claimTarget( foot, game.player().id() ) &&
            contexts.claimTarget( blade, game.saw().id() ),
        "weapon guard consumed a different attack or used the tool as victim" );
  }

  auto butcher( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    const auto boss = game.butcher( assets, { 0, 0, -2.45F } ).id();
    int wounds = 0;
    int slams = 0;
    for ( int i = 0; i < 100; ++i )
    {
      game.tick();
      if ( game.emitted( Effect::Wound ) )
        ++wounds;
      if ( game.emitted( Effect::GroundImpact, boss ) )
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
    const auto& enemy = game.butcher( assets, { 0, 0, -1.7F } );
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

  auto roofBetweenCameraAndPlayer( AssetManager& assets ) -> void
  {
    Duel game{ assets };
    CameraInput camera;
    const auto centre = game.state().m_transform.m_position;
    const auto panel = .5F * ( centre + cameraEye( camera, centre ) );
    auto model = assets.createModel(
        "test-roof", ModelShape::Box, { 4, .2F, 4 },
        assets.loadMaterial( "shingles" ), glm::vec3{ 1.F }, glm::vec3{ 1.F } );
    auto roof = std::make_unique< Roof >(
        game.encounter().m_player, panel, glm::vec3{ 4, 2, 4 },
        std::vector< Roof::Panel >{
            { .m_model = model, .m_transform = { .m_position = panel } } },
        camera );
    const auto id = roof->id();
    game.level().add( std::move( roof ) );
    game.tick();
    check( game.level().state( id ).m_appearance.m_opacity == 0.F,
           "roof between camera and player outside the house" );
    camera.m_yaw = std::numbers::pi_v< float >;
    for ( int i = 0; i < 10; ++i ) game.tick();
    check( game.level().state( id ).m_appearance.m_opacity == 1.F,
           "roof stayed hidden with a clear view" );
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
        check( game.status().m_stamina < 1.85F, "guard did not cost stamina" );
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

  // A single short pass through a known point, independent of player reach.
  auto cutThrough( Duel& game, EntityId target ) -> void
  {
    auto& level = game.level();
    const auto battle = game.encounter();
    EntityState blade;
    blade.m_transform = level.state( target ).m_transform;
    blade.m_transform.m_position.x -= 1.F;
    blade.m_physics.m_mass = 1.F;
    blade.m_physics.m_gravityEnabled = false;
    blade.m_physics.m_velocity.x = 2.F / static_cast< float >( dt );
    blade.m_geometry.m_collisionMesh.push_back(
        { .m_dimensions = glm::vec3{ .1F } } );
    setAllCollisionShapesAttribute( blade.m_geometry,
                                    CollisionShapeAttribute::Solid, false );
    setCollisionShapeAttribute( blade.m_geometry, 0,
                                CollisionShapeAttribute::Hitbox, true );
    setCollisionShapeContext( blade.m_geometry, 0,
                              battle.m_contexts.registerContext(
                                  Attack{ .m_weapon = Weapon::Saw,
                                          .m_damage = 20,
                                          .m_impulse = 0,
                                          .m_direction = { 0, 0, -1 } } ) );
    level.add( std::make_unique< Entity >( std::move( blade ) ) );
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
        setAllCollisionShapesAttribute(
            state.m_geometry, CollisionShapeAttribute::Walkable, false );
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
      cutThrough( game, base );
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
      setAllCollisionShapesAttribute(
          state.m_geometry, CollisionShapeAttribute::Walkable, false );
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
    for ( const auto* name :
          { "elder", "black-pine", "sapling", "ash", "snag" } )
    {
      Duel game{ assets };
      game.equip();
      auto& level = game.level();
      const auto battle = game.encounter();
      Trees trees{ assets, battle.m_contexts, battle.m_feedback };
      const auto bark = assets.loadMaterial( "elder-bark" );
      const auto id =
          trees.plant( level, assets.loadModel( name ), { 0, 0, -1 }, 0, bark );
      int cuts = 0, cracks = 0;
      std::set< EntityId > logs;
      for ( int i = 0; i < 150; ++i )
      {
        const bool standing = level.state( id ).m_appearance.m_visible;
        game.tick( { .m_attack = i == 0 ? Cut::Heavy : Cut::None,
                     .m_charge = i < 40 } );
        trees.addFallenWood( level );
        if ( game.emitted( Effect::Wood ) )
          ++cuts;
        if ( game.emitted( Effect::Crash ) )
        {
          ++cracks;
          check( game.emitted( Effect::Wood ),
                 "trunk must crack on the cutting stroke" );
        }
        const auto& tree = level.state( id );
        if ( !standing || tree.m_appearance.m_visible )
          continue;
        check( tree.m_geometry.m_collisionMesh.empty(),
               "tree left an invisible obstacle" );
        // Probe across the tilted trunk at the instant of the split.
        const auto& root = tree.m_transform;
        const auto axis = root.m_rotation * glm::vec3{ 0, 1, 0 };
        const auto side =
            glm::normalize( glm::cross( glm::vec3{ 0, 1, 0 }, axis ) );
        for ( int section = 0; section < 27; ++section )
        {
          const auto t = .25F + .2F * static_cast< float >( section );
          const auto centre = root.m_position + t * axis;
          const auto hit = level.traceSegment( centre - side, centre + side );
          if ( hit )
            logs.insert( hit->m_entityId );
        }
        check( logs.size() >= 2 && logs.size() <= 4,
               "a felled tree must leave two to four solid pieces" );
        for ( const auto piece : logs )
        {
          const auto& wood = level.state( piece );
          check( wood.m_appearance.m_materialOverride == bark &&
                     wood.m_appearance.m_visible &&
                     wood.m_physics.m_mass > 0.F &&
                     wood.m_physics.m_angularVelocity != glm::vec3{},
                 "missing bark or motion at split" );
        }
      }
      check( cuts == 1 && cracks == 1 && !logs.empty(), name );
      for ( const auto piece : logs )
      {
        const auto& wood = level.state( piece );
        const auto& pose = wood.m_transform;
        check( wood.m_appearance.m_visible &&
                   wood.m_updatePolicy == UpdatePolicy::Never &&
                   wood.m_physics.m_velocity == glm::vec3{} &&
                   wood.m_physics.m_angularVelocity == glm::vec3{} &&
                   pose.m_position.y > 0.F && pose.m_position.y < .45F &&
                   !wood.m_geometry.m_collisionMesh.empty(),
               "fallen timber must land, stay visible and stop simulating" );
      }
      const auto target = *logs.begin();
      cutThrough( game, target );
      game.tick();
      game.tick();
      check( !level.state( target ).m_appearance.m_visible &&
                 level.state( target ).m_geometry.m_collisionMesh.empty(),
             "landed timber did not break on a second cut" );
    }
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

  auto invalidLevels( AssetManager& assets ) -> void
  {
    for ( const auto* path : { "", "/demo", "demo/", "area//demo",
                               "area/../demo", "area/./demo", "area\\demo" } )
    {
      try
      {
        static_cast< void >( loadLevel( path ) );
      }
      catch ( const std::invalid_argument& )
      {
        continue;
      }
      throw std::runtime_error( "invalid level path accepted" );
    }
    const auto rejects = [ &assets ]( const char* json,
                                      std::string_view expected ) -> void
    {
      std::istringstream input{ json };
      try
      {
        const GameLevel level{ assets, readLevel( input ) };
      }
      catch ( const std::invalid_argument& error )
      {
        check( std::string_view{ error.what() }.contains( expected ),
               error.what() );
        return;
      }
      throw std::runtime_error( "invalid level accepted" );
    };
    rejects( R"({"version":"2.0","objects":{},"placements":{}})",
             "unsupported level version" );
    rejects(
        R"({"version":"1.2","name":" ","type":"Dungeon","objects":{},"placements":{}})",
        "missing level name" );
    rejects(
        R"({"version":"1.2","name":"Test","type":"Dungeon","audio":{"sounds":{"hitt":"gore-contact"}}})",
        "unknown sound action" );
    rejects(
        R"({"version":"1.2","name":"Test","type":"Dungeon","audio":{"sounds":{"hit":[]}}})",
        "empty sound" );
    rejects( R"({"version":"1.2","name":"Test","type":"Dungeon","objects":{
      "walker":{"type":"npc","variant":"shambler","models":{"body":"shambler"},"sounds":{"inventoryOpen":"pack-open"}}}})",
             "objects.walker: unknown field" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","objects":{
      "walker":{"type":"enemy","variant":"shambler","models":{"body":"shambler"}}}})",
        "enemy role must be regular or boss" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","objects":{
      "walker":{"type":"enemy","role":"regular","variant":"shambler","models":{"body":"shambler"},"sounds":{"groundImpact":"x"}}}})",
        "objects.walker: unknown field" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","objects":{
      "chief":{"type":"enemy","role":"boss","variant":"butcher","models":{"body":"butcher"}}}})",
        "weapon" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","objects":{
      "walker":{"type":"npc","variant":"shambler","models":{"body":"shambler"}}}})",
        "unknown type 'npc'" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","dynamicAssets":{}})",
        "dynamicAssets must be an array" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","objects":{
        "hut":{"type":"house","variant":"cabin","size":[4,3,4]}}})",
        "objects.hut: unknown field" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","objects":{
        "bird":{"type":"animal","variant":"unknown","model":"bat"}}})",
        "unknown animal variant" );
    rejects(
        R"({"version":"1.5","poolVersion":"1.0","name":"Test","type":"Dungeon","objects":{
        "pit":{"type":"fire","variant":"unknown","model":"drum"}}})",
        "unknown fire variant" );
    rejects( R"({"version":"1.1","objects":{"a":{},"a":{}},"placements":{}})",
             "duplicate key 'a'" );
    rejects(
        R"({"version":"1.1","objects":{},"placements":{"lost":[{"position":[0,0,0]}]}})",
        "Unknown object lost" );
    rejects(
        R"({"version":"1.1","objects":{"stool":{"type":"prop","model":"club-chair","solId":true}},"placements":{}})",
        "objects.stool: unknown field" );
    rejects(
        R"({"version":"1.1","objects":{"yard":{"type":"terrain","tileSize":5,
       "tiles":{"grass":{"material":"meadow"}},"rows":[["grass"],["grass","grass"]]}},"placements":{}})",
        "inconsistent terrain width" );
    rejects(
        R"({"version":"1.1","objects":{"hero":{"type":"player","models":{"body":"player"}}},
       "placements":{"hero":[{"position":[0,0,0]},{"position":[1,0,0]}]}})",
        "Only one player" );
    rejects(
        R"({"version":"1.1","objects":{"hero":{"type":"player","models":{"body":"player"}},
       "partition":{"type":"wall","size":[4,3,0.2],"inside":"brick","outside":"brick",
                    "openings":[{"type":"door","at":0},{"type":"window","at":0.2}]}},
       "placements":{"hero":[{"position":[0,0,0]}],"partition":[{"position":[1,0,1]}]}})",
        "Overlapping" );
  }

  auto levelMetadata() -> void
  {
    const auto demo = loadLevel( "demo" );
    check( demo.m_version == "1.5" && !demo.m_poolVersion.empty(),
           "level format and asset pool have separate versions" );
    check(
        std::ranges::contains( demo.m_assets, "/models/butcher" ) &&
            !std::ranges::contains( demo.m_assets, "/materials/iron" ) &&
            std::ranges::contains( demo.m_dynamicAssets, "/materials/iron" ) &&
            std::ranges::contains( demo.m_dynamicAssets,
                                   "/models/wall-chip" ) &&
            std::ranges::contains( demo.m_dynamicAssets, "/textures/smoke" ),
        "C++ asset requests must remain distinct from authored references" );
    for ( const auto* path : { "/models/club-chair", "/models/bat",
                               "/models/raven", "/models/campfire" } )
      check( std::ranges::contains( demo.m_assets, path ) &&
                 !std::ranges::contains( demo.m_dynamicAssets, path ),
             "placed objects belong in the direct asset list" );

    const auto inspect = []( const LevelDefinition& level ) -> void
    {
      const auto role =
          [ &level ]( std::string_view name ) -> EnemyDefinition::Role
      {
        const auto it = std::ranges::find( level.m_objects, name,
                                           &ObjectDefinition::m_name );
        check( it != level.m_objects.end(), "missing enemy definition" );
        return std::get< EnemyDefinition >( it->m_properties ).m_role;
      };
      check( role( "walker" ) == EnemyDefinition::Role::Regular &&
                 role( "village-boss" ) == EnemyDefinition::Role::Boss,
             "enemy roles must survive parsing" );
    };
    inspect( demo );
    std::istringstream legacy{ R"({
      "version":"1.2","name":"Legacy","type":"Dungeon",
      "objects":{
        "walker":{"type":"npc","variant":"shambler","models":{"body":"shambler"}},
        "village-boss":{"type":"boss","variant":"butcher","models":{"body":"butcher","weapon":"butcher-cleaver"}}
      },"placements":{}
    })" };
    inspect( readLevel( legacy ) );
  }

  auto levelSelection( AssetManager& assets ) -> void
  {
    const auto levels = availableLevels();
    const auto farm =
        std::ranges::find( levels, "the-farm", &LevelEntry::m_folder );
    check( farm != levels.end() && farm->m_name == "Die Farm" &&
               StartScreen{ assets, "the-farm" }.selectedFolder() == "the-farm",
           "select the farm by folder and display its German name" );
    const auto definition = loadLevel( farm->m_folder );
    check( definition.m_name == farm->m_name, "menu and level title disagree" );
    GameLevel game{ assets, definition };
    const auto start = game.position();
    for ( int tick = 0; tick < 30; ++tick )
      game.update( dt, { .m_movement = { 0, 1 },
                         .m_yaw = std::numbers::pi_v< float > * .5F - .28F } );
    check( glm::distance( game.position(), start ) > 1.F &&
               std::abs( game.position().y - start.y ) < .1F,
           "the player must be able to walk on the ground at the farm spawn" );

    const auto demo =
        std::ranges::find( levels, "demo", &LevelEntry::m_folder );
    check( demo != levels.end() && demo->m_name == "Demo" &&
               demo->m_type == "Outerworld",
           "level menu metadata" );
    const auto& following =
        demo + 1 == levels.end() ? levels.front() : *( demo + 1 );
    StartScreen menu{ assets, "demo" };
    check( menu.selectedFolder() == "demo", "preferred level" );
    engine::tools::EventQueue events;
    const auto send = [ & ]( Event event ) -> bool
    {
      events.push( event );
      events.swapQueues();
      return menu.read( events );
    };
    check( !send( { .m_key = Key::Down, .m_action = KeyAction::Pressed } ) &&
               menu.selectedFolder() == following.m_folder,
           "level selection must wrap without starting the game" );
    GamepadState pad{ .m_connected = true };
    pad.m_buttons.set( static_cast< std::size_t >( GamepadState::Button::Up ) );
    check( !send( { .m_type = EventType::Gamepad, .m_gamepad = pad } ) &&
               !send( { .m_type = EventType::Gamepad, .m_gamepad = pad } ) &&
               menu.selectedFolder() == "demo",
           "held d-pad changed level twice" );
    pad.m_buttons.reset();
    pad.m_buttons.set(
        static_cast< std::size_t >( GamepadState::Button::South ) );
    check( send( { .m_type = EventType::Gamepad, .m_gamepad = pad } ) &&
               menu.gamepad(),
           "confirm the selected level with a controller" );
  }

  class AudioLog final : public SoundEngineInterface
  {
  public:
    auto expect( AssetId music, float fade, AssetId loop,
                 const std::vector< AssetId >& effects ) -> void
    {
      check( m_preloaded.size() == 16, "missing preloaded effects" );
      check( m_music == music && m_fade == fade, "level music and fade" );
      check( m_loop == loop, "saw loop" );
      check( m_played == effects,
             "wrong actor, repeated contact or missing sound layer" );
      m_played.clear();
    }

    auto preload( AssetId sound ) -> void override
    {
      check( m_preloaded.insert( sound ).second, "sound preloaded twice" );
    }
    auto play( AssetId sound ) -> void override
    {
      m_played.push_back( sound );
    }
    auto startLoop( AssetId sound ) -> void override
    {
      check( m_loop == AssetId::None, "saw loop restarted" );
      m_loop = sound;
    }
    auto stopLoop( AssetId sound ) -> void override
    {
      check( m_loop == sound, "stopped the wrong loop" );
      m_loop = AssetId::None;
    }
    auto playMusic( AssetId sound, float fade, float ) -> void override
    {
      m_music = sound;
      m_fade = fade;
    }
    auto stopMusic( float fade ) -> void override
    {
      m_music = AssetId::None;
      m_fade = fade;
    }
    auto duckMusic( float, float, float ) -> void override
    {
    }

  private:
    std::set< AssetId > m_preloaded;
    std::vector< AssetId > m_played;
    AssetId m_music{}, m_loop{};
    float m_fade{};
  };

  auto levelAudio( AssetManager& assets ) -> void
  {
    const auto id = [ & ]( std::string_view name ) -> AssetId
    {
      return assets.loadSound( name )->id();
    };
    const auto definition = loadLevel( "demo" );
    AudioLog output;
    Soundscape audio{ assets, output, definition };
    for ( int visit = 0; visit < 2; ++visit )
    {
      const GameLevel level{ assets, definition };
      check( level.hasBoss() && level.bossHealth() == 1.F &&
                 level.objectIds( "village-boss" ).size() == 1 &&
                 level.objectIds( "walker" ).size() == 6,
             "demo enemy placements" );
      audio.bindActors( level );
      audio.start();
      output.expect( id( "d-trance" ), 10.F, AssetId::None, {} );
      const auto boss = level.objectIds( "village-boss" ).front();
      const auto hero = level.objectIds( "survivor" ).front();
      audio.play( { { .m_effect = Effect::Flesh, .m_actor = boss },
                    { .m_effect = Effect::Flesh, .m_actor = boss },
                    { .m_effect = Effect::Wound, .m_actor = hero },
                    { .m_effect = Effect::GroundImpact, .m_actor = boss },
                    { .m_effect = Effect::Block, .m_actor = hero } },
                  true );
      audio.play( {}, true );
      output.expect(
          id( "d-trance" ), 10.F, id( "chainsaw-idle-loop" ),
          { id( "chainsaw-swing" ), id( "gore-contact" ), id( "gore-bones" ),
            id( "gore-splatter" ), id( "gore-contact" ),
            id( "chainsaw-stone-impact" ), id( "guard-impact" ) } );
      audio.inventory( true );
      audio.inventory( false );
      audio.defeat();
      output.expect(
          AssetId::None, .95F, AssetId::None,
          { id( "pack-open" ), id( "pack-close" ), id( "defeat" ) } );
    }
  }

  auto modelMaterials( AssetManager& assets ) -> void
  {
    const auto door = assets.loadModel( "barn-door.uv-1m" );
    const auto gable = assets.loadModel( "gable-loft" );
    const auto wood = assets.loadMaterial( "redwood" );
    check( door->data().m_parts.at( 0 ).materialId() == wood->id() &&
               gable->data().m_parts.at( 0 ).materialId() == wood->id(),
           "two models must use the same material asset" );
    std::istringstream input{ R"({
      "version": "1.2", "name": "Materials", "type": "Test",
      "objects": {
        "door":{"type":"prop","model":"barn-door.uv-1m"},
        "steel":{"type":"prop","model":"barn-door.uv-1m","material":"iron"},
        "hero":{"type":"player","models":{"body":"player"}}
      },
      "placements": {
        "door":[{"position":[0,0,4]}],
        "steel":[{"position":[4,0,4]}],
        "hero":[{"position":[0,0,0]}]
      }
    })" };
    const GameLevel level{ assets, readLevel( input ) };
    const auto& world = level.world().activeLevel();
    const auto doors = level.objectIds( "door" );
    const auto steelDoors = level.objectIds( "steel" );
    check( doors.size() == 1 && steelDoors.size() == 1, "door placements" );
    const auto& plain = world.state( doors.front() );
    const auto& steel = world.state( steelDoors.front() );
    check( !plain.m_appearance.m_materialOverride &&
               steel.m_appearance.m_materialOverride ==
                   assets.loadMaterial( "iron" ) &&
               door->data().m_parts.at( 0 ).materialId() == wood->id(),
           "an override must leave the shared model and its other instances "
           "intact" );
  }

  auto wallLamp( AssetManager& assets ) -> void
  {
    // Look at the actual submissions, including the independent point light.
    class Probe final : public DrawInterface
    {
      AssetId m_lamp;
      int m_fixtures{}, m_lights{};
      float m_opacity{};

    public:
      explicit Probe( AssetId lamp ) : m_lamp{ lamp }
      {
      }
      auto verify( int expected, float opacity = 1.F ) const -> void
      {
        check( m_fixtures == expected,
               "wall lamp outlived its bracket or vanished too soon" );
        check( m_lights == expected, "wall lamp and light disagree" );
        if ( expected )
          check( m_opacity == opacity, "fixture did not fade with the wall" );
      }
      auto pushModel( const Model& model, const RenderStates& states )
          -> void override
      {
        if ( model.id() == m_lamp )
        {
          ++m_fixtures;
          m_opacity = states.m_current.m_appearance.m_opacity;
        }
      }
      auto pushLight( const LightSettings& light, const RenderStates& states )
          -> void override
      {
        if ( light.m_type == LightType::Point &&
             glm::distance( states.m_current.m_transform.m_position,
                            glm::vec3{ 3.25F, 1.72F, -1.13F } ) < .1F )
          ++m_lights;
      }
      auto pushBox( glm::vec3, const RenderStates& ) -> void override
      {
      }
      auto pushCamera( const glm::mat4&, const RenderStates& ) -> void override
      {
      }
      auto pushDebug( const RenderState&, const Model* ) -> void override
      {
      }
      auto pushSprite( const Sprite& ) -> void override
      {
      }
      auto pushFilledArea( const FilledArea& ) -> void override
      {
      }
      auto pushRectangle( const Rectangle& ) -> void override
      {
      }
      auto pushText( const Text& ) -> void override
      {
      }
      auto pushParticleBatch( const ParticleBatch& ) -> void override
      {
      }
      auto pushDecal( const Decal& ) -> void override
      {
      }
    };
    std::istringstream input{ R"({
        "version":"1.1",
        "objects":{
          "house":{"type":"house","variant":"cabin"},
          "hero":{"type":"player","models":{"body":"player"}},
          "tool":{"type":"weapon","variant":"saw","model":"chainsaw"},
          "ground":{"type":"floor","size":[20,0.02,20],"materials":{"surface":"pavers"}}
        },
        "placements":{
          "house":[{"position":[0,0,0],"rotation":[0,90,0]}],
          "hero":[{"position":[0,0,0]}],
          "tool":[{"position":[4,0.16,0]}],
          "ground":[{"position":[0,-0.01,0]}]
        }
      })" };
    auto definition = readLevel( input );
    const auto verify = [ & ]( const Level& level, int expected,
                               float opacity = 1.F ) -> void
    {
      Probe probe{ assets.loadModel( "wall-lamp" )->id() };
      level.draw( probe );
      probe.verify( expected, opacity );
    };
    // Hiding the facade for the camera leaves its lighting intact.
    {
      GameLevel game{ assets, definition };
      for ( int i = 0; i < 5; ++i )
        game.update( dt, { .m_view = View::Isometric } );
      verify( game.world().activeLevel(), 1, 0.F );
    }
    // Saw through either side of the door on a rotated cabin.
    for ( const float z : { 1.16F, -1.16F } )
    {
      for ( auto& placement : definition.m_placements )
      {
        if ( placement.m_objectName == "hero" )
          placement.m_position = { 3.55F, 0, z };
        if ( placement.m_objectName == "tool" )
          placement.m_position.z = z;
      }
      GameLevel game{ assets, definition };
      const auto& level = game.world().activeLevel();
      constexpr float yaw = std::numbers::pi_v< float > * .5F;
      game.update( dt, { .m_yaw = yaw, .m_interact = true } );
      for ( int i = 0; i < 30; ++i ) game.update( dt, { .m_yaw = yaw } );
      verify( level, 1 );
      const auto intact = [ & ]() -> bool
      {
        return level.traceSegment( { 2.68F, 1.97F, z }, { 2.4F, 1.97F, z } )
            .has_value();
      };
      check( intact(), "missing wall at bracket height" );
      for ( int i = 0; i < 60; ++i )
        game.update(
            dt, { .m_yaw = yaw, .m_attack = i == 0 ? Cut::Light : Cut::None } );
      check( !intact(), "saw did not reach bracket height" );
      verify( level, z > 0 ? 1 : 0 );
    }
  }

  auto placedProps( AssetManager& assets ) -> void
  {
    std::istringstream input{ R"({
      "version": "1.1",
      "objects": {
        "chair": {"type":"prop","model":"club-chair","destructible":true,"health":20},
        "floor": {"type":"floor","size":[20,0.1,20],"materials":{"surface":"pavers"}},
        "hero": {"type":"player","models":{"body":"player"}},
        "saw": {"type":"weapon","variant":"saw","model":"chainsaw"},
        "unused": {"type":"prop","model":"not-installed"}
      },
      "placements": {
        "chair": [{"position":[0,0,-1]}, {"position":[4,0,-1],"health":120},
                  {"position":[-4,0,-1],"solid":false,"destructible":false}],
        "floor": [{"position":[0,0,0]}],
        "hero": [{"position":[0,0,0]}],
        "saw": [{"position":[0.5,0.16,0]}]
      }
    })" };
    auto definition = readLevel( input );
    check(
        std::get< PropDefinition >( definition.m_objects.front().m_properties )
                .m_health == 20,
        "prop definition lost its default health" );
    for ( int pass = 0; pass < 2; ++pass )
    {
      // Use the identical cut on both chairs, swapping only their placements.
      GameLevel game{ assets, definition };
      const auto ids = game.objectIds( "chair" );
      check( ids.size() == 3 && ids[ 0 ] != ids[ 1 ] &&
                 game.objectName( ids[ 1 ] ) == "chair" &&
                 game.objectIds( "unused" ).empty(),
             "one entity per placement, no entity for a definition" );
      const auto& level = game.world().activeLevel();
      const auto& third =
          level.state( ids[ 2 ] ).m_geometry.m_collisionMesh.at( 0 );
      check( !hasCollisionShapeAttribute( third,
                                          CollisionShapeAttribute::Solid ) &&
                 !hasCollisionShapeAttribute(
                     third, CollisionShapeAttribute::Hurtbox ),
             "solid and destructible overrides" );
      const auto target = ids[ static_cast< std::size_t >( pass ) ];
      check( game.pickupReady() && !game.hasBoss(),
             "standalone player and pickup" );
      game.update( dt, { .m_interact = true } );
      for ( int i = 0; i < 30; ++i ) game.update( dt, {} );
      bool hit = false;
      for ( int i = 0; i < 80; ++i )
      {
        game.update( dt, { .m_attack = i == 0 ? Cut::Heavy : Cut::None,
                           .m_charge = i < 25 } );
        for ( const auto& cue : game.feedback() )
          hit |= cue.m_effect == Effect::Wood;
      }
      check(
          hit && level.state( target ).m_appearance.m_visible == ( pass == 1 ),
          "one saw cut must only destroy the weaker chair" );
      std::swap( definition.m_placements.at( 0 ).m_position,
                 definition.m_placements.at( 1 ).m_position );
    }
  }

  auto levelConstruction( AssetManager& assets ) -> void
  {
    std::ifstream input{ "tests/fixtures/level-construction.json" };
    check( input.is_open(), "missing level construction fixture" );
    const auto definition = readLevel( input );
    std::weak_ptr< const Model > chair;
    {
      GameLevel game{ assets, definition };
      chair = assets.loadModel( "club-chair" );
      const auto& level = game.world().activeLevel();
      const auto yard = game.objectIds( "yard" );
      check(
          yard.size() == 1 &&
              level.state( yard.front() ).m_geometry.m_collisionMesh.size() ==
                  1,
          "terrain should have a single collision surface" );
      for ( const float x : { -42.F, -15.F, 0.F, 15.F, 42.F } )
      {
        const auto surface = level.traceSegment( { x, 1, 39 }, { x, -1, 39 } );
        check( surface && surface->m_entityId == yard.front(),
               "terrain seam or extra collision plane" );
      }
      const auto chairs = game.objectIds( "kitchen-chair" );
      check( chairs.size() == 6 && !chair.expired(),
             "two guardhouses with three chairs each" );
      const auto rotated = level.state( chairs[ 3 ] ).m_transform.m_position;
      check( std::abs( rotated.x + 5.1F ) < .001F &&
                 std::abs( rotated.z - 23.2F ) < .001F,
             "house contents must rotate with the building" );
      const auto boss = game.objectIds( "boss" );
      const auto red = game.objectIds( "red-light" );
      check( boss.size() == 1 && red.size() == 1 &&
                 level.parentOf( red.front() ) == boss.front(),
             "boss light must follow the correct placement" );
      const auto doors = level.traceSegment( { 25, 1, 0 }, { 23, 1, 0 } );
      const auto window =
          level.traceSegment( { 25, 1.4F, 5 }, { 23, 1.4F, 5 } );
      const auto outside = level.traceSegment( { 25, 1, 7 }, { 23, 1, 7 } );
      const auto inside = level.traceSegment( { 1, 1, 1 }, { 1, 1, -1 } );
      check( !doors && window && outside && inside,
             "hall door, glazing and walls" );
      const auto vulnerable = [ &level ]( EntityId id ) -> bool
      {
        return hasCollisionShapeAttribute(
            level.state( id ).m_geometry.m_collisionMesh.at( 0 ),
            CollisionShapeAttribute::Hurtbox );
      };
      check( outside && inside && vulnerable( outside->m_entityId ) &&
                 !vulnerable( inside->m_entityId ),
             "destructible wall and solid firewall" );
      const auto roof = game.objectIds( "hall" );
      check( roof.size() == 1, "missing roof" );
      const auto saw = game.objectIds( "saw" );
      const auto survivor = game.objectIds( "survivor" );
      check( saw.size() == 1 && survivor.size() == 1 &&
                 !level.parentOf( saw.front() ),
             "the saw must start as a separate pickup" );
      constexpr float yaw = 1.29079633F;
      const PlayerInput forward{ .m_movement = { 0, 1 }, .m_yaw = yaw };
      for ( int i = 0; i < 15; ++i ) game.update( dt, forward );
      check( game.pickupReady(), "cannot reach the saw in the yard" );
      game.update( dt, { .m_yaw = yaw, .m_interact = true } );
      for ( int i = 0; i < 30; ++i ) game.update( dt, { .m_yaw = yaw } );
      check( level.parentOf( saw.front() ) == survivor.front(),
             "pickup must attach the placed saw to the player" );
      for ( int i = 0; i < 85; ++i ) game.update( dt, forward );
      check( game.player().m_equipped && game.position().x < 23 &&
                 game.position().y > 0 &&
                 level.state( roof.front() ).m_appearance.m_opacity < .1F,
             "enter the hall and fade the roof" );
      const auto offset = level.state( red.front() ).m_transform.m_position -
                          level.state( boss.front() ).m_transform.m_position;
      check(
          std::abs( glm::length( offset ) - std::hypot( .8F, 1.4F ) ) < .001F,
          "lamp detached from patrolling boss" );
      for ( int i = 0; i < 85; ++i )
        game.update( dt, { .m_movement = { 0, -1 }, .m_yaw = yaw } );
      check( game.position().x > 25 &&
                 level.state( roof.front() ).m_appearance.m_opacity > .9F,
             "leave the hall and restore the roof" );
    }
    check( chair.expired(),
           "level definition retained a runtime asset after unloading" );
    const GameLevel reloaded{ assets, definition };
    check( !reloaded.player().m_hasSaw &&
               reloaded.objectIds( "kitchen-chair" ).size() == 6,
           "reload leaked state from the previous visit" );
  }

  auto placedHouse( AssetManager& assets ) -> void
  {
    std::istringstream input{ R"({
      "version":"1.5","poolVersion":"1.0","name":"Test","type":"Outerworld",
      "objects":{
        "hero":{"type":"player","models":{"body":"player"}},
        "armchair":{"type":"prop","model":"club-chair"},
        "bird":{"type":"animal","variant":"raven","model":"raven"},
        "fire":{"type":"fire","variant":"campfire","model":"campfire"},
        "hut":{"type":"house","variant":"cabin","placements":{
          "armchair":[{"position":[1,0,0]}],
          "bird":[{"position":[0,4,0]}],
          "fire":[{"position":[0,0,5]}]}}
      },
      "placements":{
        "hero":[{"position":[0,0,0]}],
        "hut":[{"position":[10,0,12],"rotation":[0,90,0]}],
        "fire":[{"position":[-3,0,1]}]
      }
    })" };
    const GameLevel game{ assets, readLevel( input ) };
    const auto& level = game.world().activeLevel();
    const auto at = [ & ]( std::string_view name, float x, float z ) -> bool
    {
      return std::ranges::any_of(
          game.objectIds( name ),
          [ & ]( EntityId id ) -> bool
          {
            const auto pos = level.state( id ).m_transform.m_position;
            return std::abs( pos.x - x ) < .001F &&
                   std::abs( pos.z - z ) < .001F;
          } );
    };
    check( at( "armchair", 10, 11 ) && at( "bird", 10, 12 ) &&
               at( "fire", 15, 12 ) && at( "fire", -3, 1 ),
           "house contents must rotate independently of world placements" );
  }

  auto recovery( AssetManager& assets ) -> void
  {
    const auto definition = loadLevel( "demo" );
    Remains lost{ .m_gore = 125 };
    {
      const GameLevel firstVisit{ assets, definition };
      lost.m_position = firstVisit.position();
    }
    GameLevel game{ assets, definition, lost };
    check( game.objectIds( "farmhouse" ).size() == 6 &&
               game.objectIds( "barn" ).size() == 4 &&
               game.objectIds( "station" ).size() == 3 &&
               game.objectIds( "cabin" ).size() == 5 &&
               game.objectIds( "club-chair" ).size() == 11 &&
               game.objectIds( "bat" ).size() == 4 &&
               game.objectIds( "raven" ).size() == 5 &&
               game.objectIds( "campfire" ).size() == 1 &&
               game.objectIds( "burning-barrel" ).size() == 9,
           "demo placements after respawn" );
    const auto lights = game.objectIds( "lamp-light" );
    const auto lamps = game.objectIds( "table-lamp" );
    check( lights.size() == 14 && lamps.size() == lights.size(),
           "demo workbench lighting" );
    const auto& world = game.world().activeLevel();
    for ( std::size_t i = 0; i < lights.size(); ++i )
    {
      const auto bench = world.parentOf( lamps[ i ] );
      check( bench && game.objectName( bench ) == "workbench" &&
                 world.parentOf( lights[ i ] ) == bench,
             "lamp and light share their workbench" );
    }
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
    check( game.position().x > 146.F && !game.bossEngaged(),
           "leave the house before the boss notices the player" );
    const PlayerInput focus{ .m_yaw = -std::numbers::pi_v< float > * .5F,
                             .m_focus = true };
    game.update( dt, focus );
    check( game.focused() && game.focusPoint() && game.bossEngaged(),
           "first press must focus the visible boss beyond 16 metres" );
    game.update( dt, focus );
    check( !game.focused() && !game.focusPoint(),
           "second press must release the target" );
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
    focusButton();
    invalidLevels( assets );
    levelMetadata();
    levelSelection( assets );
    levelAudio( assets );
    modelMaterials( assets );
    wallLamp( assets );
    placedProps( assets );
    levelConstruction( assets );
    placedHouse( assets );
    recovery( assets );
    props( assets );
    animatedDimensions( assets );
    stackedCrates( assets );
    butcher( assets );
    victory( assets );
    roofBetweenCameraAndPlayer( assets );
    farmhouseRoof( assets );
    movement( assets );
    evadeBetweenSwings( assets );
    guard( assets );
    simultaneousAttacks( assets );
    equipment( assets );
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
