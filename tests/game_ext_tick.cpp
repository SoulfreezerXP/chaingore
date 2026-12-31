#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <functional>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <iostream>
#include <memory>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "engine/debug_keys.h"
#include "engine/game/animation.h"
#include "engine/game/asset_id.h"
#include "engine/game/event.h"
#include "engine/game/model.h"
#include "engine/game/particle_batch.h"
#include "engine/game_ext/camera.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/level_registry.h"
#include "engine/game_ext/light.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/scene_renderer.h"
#include "engine/game_ext/trigger_message.h"
#include "engine/game_ext/world.h"
#include "engine/renderer/collision_debug.h"
#include "engine/renderer/performance_metrics.h"
#include "engine/tools/event_queue.h"
#include "engine/tools/input_processor.h"

namespace
{
  using namespace engine::game_ext;
  constexpr double dt = 1.0 / 50.0;

  static_assert( std::is_same_v< decltype( TriggerState::m_transform ),
                                 const TransformState& > );
  static_assert( std::is_same_v< decltype( TriggerState::m_geometry ),
                                 const GeometryState& > );
  static_assert( std::is_same_v< decltype( TriggerState::m_animation ),
                                 const std::optional< AnimationState >& > );

  auto check( bool ok, const char* message ) -> void
  {
    if ( !ok )
      throw std::runtime_error( message );
  }

  auto near( float a, float b ) -> bool
  {
    return std::abs( a - b ) < .0001F;
  }

  struct Scene
  {
    std::vector< RenderStates > models, cameras, lights;
    std::vector< RenderState > geometry;
  };

  class SceneProbe final : public SceneRenderer
  {
    Scene m_scene;

  public:
    [[nodiscard]] auto scene() const -> const Scene&
    {
      return m_scene;
    }

    auto submitModel( const engine::game::Model&, const RenderStates& states )
        -> void override
    {
      m_scene.models.emplace_back( states );
    }

    auto submitCamera( const glm::mat4& projection, const RenderStates& states )
        -> void override
    {
      check( projection[ 3 ][ 3 ] == 0.F, "wrong camera projection" );
      m_scene.cameras.emplace_back( states );
    }

    auto submitLight( const LightSettings& light, const RenderStates& states )
        -> void override
    {
      check( light.m_type == LightType::Spot && near( light.m_radius, 4.F ),
             "light settings lost" );
      m_scene.lights.emplace_back( states );
    }

    auto submitDebug( const RenderState& current, const engine::game::Model* )
        -> void override
    {
      m_scene.geometry.emplace_back( current );
    }
  };

  struct Record
  {
    std::function< void( const Level&, UpdateState& ) > m_update;
    std::function< void( const std::vector< TriggerMessage >&, TriggerState ) >
        m_trigger;
    std::vector< TriggerMessage > m_messages;
    int m_calls{};
  };

  class Probe final : public Entity
  {
    Record m_record;

  public:
    using Entity::Entity;

    auto record() -> Record&
    {
      return m_record;
    }

  protected:
    auto update( double seconds, const Level& level,
                 const EntityState& oldState, UpdateState& newState )
        -> void override
    {
      check( seconds == dt, "tick duration" );
      check( &oldState == &level.state( id() ) &&
                 &oldState.m_transform != &newState.transform(),
             "wrong or aliased update buffers" );
      if ( m_record.m_update )
        m_record.m_update( level, newState );
    }

    auto onTrigger( const std::vector< TriggerMessage >& messages,
                    TriggerState newState ) -> void override
    {
      ++m_record.m_calls;
      m_record.m_messages = messages;
      if ( m_record.m_trigger )
        m_record.m_trigger( messages, newState );
    }
  };

  auto cube( glm::vec3 center, float size = 1.F ) -> EntityState
  {
    EntityState state;
    state.m_transform.m_position = center;
    state.m_geometry.m_collisionMesh.push_back(
        { .m_dimensions = glm::vec3{ size } } );
    Entity::setAllCollisionShapesAttribute(
        state, CollisionShapeAttribute::ReceiveContacts, true );
    return state;
  }

  auto add( Level& level, EntityState state ) -> Probe&
  {
    auto probe = std::make_unique< Probe >( std::move( state ) );
    auto& ref = *probe;
    level.add( std::move( probe ) );
    return ref;
  }

  auto move( Probe& probe, glm::vec3 travel ) -> void
  {
    probe.record().m_update = [ travel ]( const Level&,
                                          UpdateState& newState ) -> void
    {
      newState.setPosition( newState.transform().m_position + travel );
      newState.physics().m_velocity = travel / static_cast< float >( dt );
    };
  }

  auto registrySelection() -> void
  {
    static_assert(
        std::is_same_v< decltype( std::declval< UpdateState& >().transform() ),
                        const TransformState& > );
    static_assert(
        std::is_same_v< decltype( std::declval< UpdateState& >().geometry() ),
                        const GeometryState& > );
    const auto view = glm::orthoRH_NO( -6.F, 6.F, -6.F, 6.F, -6.F, 6.F );
    Level level;
    int updates{};
    const auto probe = [ & ]( float x, UpdatePolicy policy ) -> Probe&
    {
      auto state = cube( { x, 0, 0 } );
      state.m_updatePolicy = policy;
      auto& entity = add( level, state );
      entity.record().m_update = [ & ]( const Level&, UpdateState& ) -> void
      {
        ++updates;
      };
      return entity;
    };
    probe( 0, UpdatePolicy::Near );
    probe( 10, UpdatePolicy::Near );
    auto& distant = probe( 30, UpdatePolicy::Near );
    auto& always = probe( 50, UpdatePolicy::Always );
    probe( -3, UpdatePolicy::Never );
    always.record().m_update = [ & ]( const Level& current,
                                      UpdateState& ) -> void
    {
      ++updates;
      current.sendTriggerMessage( distant.id(), 33 );
    };
    level.update( dt, view );
    check( updates == 3 && distant.record().m_calls == 1 &&
               distant.record().m_messages.front().m_contextId == 33,
           "near, always, never or out-of-view signal selection" );
    SceneProbe local, map;
    level.draw( local, view );
    level.draw( map, glm::orthoRH_NO( -60.F, 60.F, -60.F, 60.F, -60.F, 60.F ) );
    check(
        local.scene().geometry.size() == 2 && map.scene().geometry.size() == 5,
        "draw used update padding or a different camera" );
  }

  auto registryQueryPaths() -> void
  {
    LevelRegistry registry;
    const Probe entity;
    const auto view = glm::orthoRH_NO( -6.F, 6.F, -6.F, 6.F, -6.F, 6.F );
    auto wide = cube( { -3, 0, 0 }, 6.F );
    wide.m_updatePolicy = UpdatePolicy::Always;
    registry.update( 0, entity, wide );
    auto fixed = cube( { 1, 0, 0 } );
    fixed.m_updatePolicy = UpdatePolicy::Never;
    registry.update( 1, entity, fixed );
    registry.update( 2, entity, cube( { 10, 0, 0 } ) );

    // Same view, first with a range scan, then with row lookups.
    using Ids = LevelRegistry::Candidates;
    const auto verify = [ & ]() -> void
    {
      check(
          registry.updateCandidates( view ) == Ids{ 0, 2 } &&
              registry.drawCandidates( view ) == Ids{ 0, 1 } &&
              registry.query( glm::vec3{ -3 }, glm::vec3{ 3 } ) == Ids{ 0, 1 },
          "incorrect order, duplicate or missing registry entry" );
    };
    verify();
    const auto distant = cube( { 0, 0, 200 } );
    for ( std::size_t i = 3; i < 2048; ++i )
      registry.update( i, entity, distant );
    verify();

    // Found via Always and multiple cells, before some lower indices.
    registry.update( 2048, entity, wide );
    check( registry.updateCandidates( view ) == Ids{ 0, 2, 2048 } &&
               registry.drawCandidates( view ) == Ids{ 0, 1, 2048 },
           "new entry missing, duplicated or out of registration order" );
    registry.update( 2048, entity, distant );
    verify();
  }

  auto registryAtHorizon() -> void
  {
    const Camera camera{ {}, Projection::Perspective };
    const TransformState pose{ .m_position = { 24.F, 0.F, 120.F } };
    const auto view = camera.viewProjection( pose, 1.F );
    Level level;
    int calls{};
    const auto place = [ & ]( glm::vec3 offset,
                              UpdatePolicy policy = UpdatePolicy::Near ) -> void
    {
      auto state = cube( pose.m_position + offset );
      state.m_updatePolicy = policy;
      add( level, state ).record().m_update = [ & ]( const Level&,
                                                     UpdateState& ) -> void
      {
        ++calls;
      };
    };
    place( { 0, 0, 20 } );
    place( { 17, 0, 20 } );  // Within half a screen beyond the right edge.
    place( { -50, 0, 20 } );
    place( { 0, 0, -24 } );
    place( { 0, 0, 160 } );
    place( { 0, 0, 180 }, UpdatePolicy::Always );
    level.update( dt, view );
    check(
        calls == 3,
        "horizontal camera selected the whole world or lost the near margin" );
    SceneProbe main, overview;
    level.draw( main, view );
    check( main.scene().geometry.size() == 1,
           "perspective draw ignored view boundaries" );
    const Camera ortho;
    level.draw( overview, ortho.viewProjection( pose, 1.F ) );
    check( overview.scene().geometry.size() == 3,
           "haze limited orthographic range" );
  }

  auto registryMovement() -> void
  {
    const auto view = glm::orthoRH_NO( -6.F, 6.F, -6.F, 6.F, -6.F, 6.F );
    Level level;
    auto& actor = add( level, cube( { 0, 0, 0 } ) );
    auto wall = cube( { 26, 0, 0 } );
    wall.m_updatePolicy = UpdatePolicy::Never;
    wall.m_physics.m_mass = 5.F;
    auto& obstacle = add( level, wall );
    move( actor, { 60, 0, 0 } );
    level.update( dt, view );
    check( near( level.state( actor.id() ).m_transform.m_position.x, 25.F ) &&
               obstacle.record().m_calls == 1 &&
               level.state( obstacle.id() ).m_transform.m_position.y == 0.F,
           "crossing the active region skipped an obstacle or integrated a "
           "passive body" );
    SceneProbe before, corrected, desired;
    level.draw( before, view );
    level.draw( corrected,
                glm::orthoRH_NO( 20.F, 30.F, -6.F, 6.F, -6.F, 6.F ) );
    level.draw( desired, glm::orthoRH_NO( 54.F, 66.F, -6.F, 6.F, -6.F, 6.F ) );
    check( before.scene().geometry.empty() &&
               corrected.scene().geometry.size() == 2 &&
               desired.scene().geometry.empty(),
           "registry did not use corrected position" );
    for ( int tick = 0; tick < 4; ++tick )
    {
      level.update( dt, view );
      check(
          near( level.state( actor.id() ).m_transform.m_position.x, 25.F ) &&
              near( level.previousState( actor.id() ).m_transform.m_position.x,
                    25.F ),
          "inactive buffers alternated or a distant body kept moving" );
    }

    Level falling;
    auto body = cube( { 0, 0, 0 } );
    body.m_physics.m_mass = 1.F;
    body.m_physics.m_velocity.x = 1200.F;
    auto& moving = add( falling, body );
    falling.update( dt, view );
    SceneProbe after;
    falling.draw( after, view );
    check(
        after.scene().geometry.empty() &&
            near( falling.state( moving.id() ).m_transform.m_position.x, 24.F ),
        "physics-only motion did not refresh the registry" );
  }

  auto registryBounds() -> void
  {
    const auto view = glm::orthoRH_NO( -6.F, 6.F, -6.F, 6.F, -6.F, 6.F );
    Level level;
    using engine::game::Model;
    Model::Data data;
    data.m_dimensions =
        Model::Dimensions{ .m_center = {},
                           .m_naturalDimensions = { 1, 1, 1 },
                           .m_maxDimensions = { 1, 1, 10 },
                           .m_maxDimensionsOffset = { 0, 0, -5 } };
    auto model = std::make_shared< Model >( engine::game::AssetId::None,
                                            std::move( data ) );
    level.add( std::make_unique< ModelEntity >(
        model, TransformState{ .m_position = { 25, 0, 0 },
                               .m_rotation = glm::angleAxis(
                                   glm::radians( 90.F ), glm::vec3{ 0, 1, 0 } ),
                               .m_scale = { 1, 1, 2 } } ) );
    auto& rotor = add( level, cube( { -10, 0, 0 } ) );
    rotor.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      auto tool = newState.geometry().m_collisionMesh.front();
      tool.m_position = { 0, 0, 3 };
      newState.setCollisionShape( 0, tool );
      newState.setScale( { 1, 1, 3 } );
      newState.setRotation(
          glm::angleAxis( glm::radians( 90.F ), glm::vec3{ 0, 1, 0 } ) );
    };
    SceneProbe before, after;
    level.draw( before, view );
    level.update( dt, view );
    level.draw( after, view );
    check( before.scene().models.size() == 1 &&
               before.scene().geometry.size() == 1 &&
               after.scene().models.size() == 1 &&
               after.scene().geometry.size() == 2 &&
               near( after.scene().geometry.back().m_transform.m_position.x,
                     -10.F ),
           "rotated and scaled maximum dimensions, offset, or changed shape "
           "missing from view" );
  }

  auto registryLighting() -> void
  {
    Level level;
    const auto view = glm::orthoRH_NO( -6.F, 6.F, -6.F, 6.F, -6.F, 6.F );
    auto caster = cube( { 12, 0, 0 } );
    caster.m_appearance.m_castsShadow = true;
    auto& object = add( level, caster );
    add( level, cube( { 12, 0, 2 } ) );
    level.add( std::make_unique< Light >(
        LightSettings{ .m_type = LightType::Spot, .m_radius = 4.F },
        TransformState{ .m_position = { 9, 0, 0 } } ) );
    SceneProbe scene;
    level.draw( scene, view );
    check( scene.scene().lights.size() == 1 &&
               scene.scene().geometry.size() == 1 &&
               scene.scene().geometry.front().m_appearance.m_castsShadow,
           "light reaching into view lost its offscreen caster" );
    level.add( std::make_unique< Light >(
        LightSettings{ .m_type = LightType::Spot, .m_radius = 4.F },
        TransformState{ .m_position = { 9, 0, 2 } } ) );
    SceneProbe shared;
    level.draw( shared, view );
    check( shared.scene().lights.size() == 2 &&
               shared.scene().geometry.size() == 1,
           "two lights must share a single offscreen caster" );
    object.record().m_update = []( const Level&, UpdateState& state ) -> void
    {
      state.appearance().m_castsShadow = false;
    };
    level.update( dt );
    SceneProbe hidden;
    level.draw( hidden, view );
    check( hidden.scene().geometry.empty(),
           "stale shadow after appearance-only update" );
  }

  auto wakeOnTrigger() -> void
  {
    Level level;
    auto initial = cube( {} );
    initial.m_updatePolicy = UpdatePolicy::Never;
    auto& receiver = add( level, initial );
    auto& sender = add( level, cube( { 10, 0, 0 } ) );
    sender.record().m_update = [ & ]( const Level& current,
                                      UpdateState& state ) -> void
    {
      current.sendTriggerMessage( receiver.id(), 1 );
      state.setUpdatePolicy( UpdatePolicy::Never );
    };
    int updates = 0;
    receiver.record().m_trigger = []( const auto&, TriggerState state ) -> void
    {
      state.m_updatePolicy = UpdatePolicy::Near;
      state.m_appearance.m_opacity = .5F;
    };
    receiver.record().m_update = [ & ]( const Level&,
                                        UpdateState& state ) -> void
    {
      ++updates;
      state.physics().m_velocity.x = 2.F;
      state.setUpdatePolicy( UpdatePolicy::Never );
    };
    level.update( dt );
    check( updates == 0 && receiver.record().m_calls == 1 &&
               level.previousState( receiver.id() ) == initial,
           "trigger edited the old state or woke a receiver too soon" );
    for ( int i = 0; i < 4; ++i ) level.update( dt );
    const auto& finalState = level.state( receiver.id() );
    check( updates == 1 && finalState.m_updatePolicy == UpdatePolicy::Never &&
               near( finalState.m_appearance.m_opacity, .5F ) &&
               near( finalState.m_physics.m_velocity.x, 2.F ) &&
               finalState == level.previousState( receiver.id() ),
           "lost a trigger or physics write after going back to sleep" );
  }

  auto dirtyStateCopies() -> void
  {
    // Each write must survive the next buffer swap on its own.
    const auto checkWrite = []( const auto& write ) -> void
    {
      Level level;
      auto initial = cube( {} );
      initial.m_animation = AnimationState{ .m_clipIndex = 0 };
      auto& actor = add( level, initial );
      actor.record().m_update = write;
      level.update( dt );
      const auto changed = level.state( actor.id() );
      check( changed != initial && !changed.m_dirty &&
                 level.previousState( actor.id() ) == initial,
             "a write leaked into the previous state or published its flag" );
      actor.record().m_update = {};
      level.update( dt );
      check( level.state( actor.id() ) == changed,
             "isolated state change lost at the next swap" );
    };
    checkWrite(
        []( const Level&, UpdateState& state ) -> void
        {
          state.setOpacity( .5F );
        } );
    checkWrite(
        []( const Level&, UpdateState& state ) -> void
        {
          state.setVisible( false );
        } );
    checkWrite(
        []( const Level&, UpdateState& state ) -> void
        {
          state.setAnimationRepeat( false );
        } );
    checkWrite(
        []( const Level&, UpdateState& state ) -> void
        {
          state.physics().m_velocity.x = 2.F;
        } );
    checkWrite(
        []( const Level&, UpdateState& state ) -> void
        {
          state.appearance().m_castsShadow = true;
        } );
    checkWrite(
        []( const Level&, UpdateState& state ) -> void
        {
          Entity::setCollisionShapeContext( state, 0, 7 );
        } );
  }

  auto snapshots() -> void
  {
    World world;
    Level level;
    auto& a = add( level, cube( { 0, 0, 0 } ) );
    auto& b = add( level, cube( { 7, 0, 0 } ) );
    move( a, { 1, 0, 0 } );
    b.record().m_update = [ & ]( const Level& current,
                                 UpdateState& newState ) -> void
    {
      newState.setPosition(
          { 7.F, current.state( a.id() ).m_transform.m_position.x, 0.F } );
    };
    world.add( std::move( level ) );
    world.add( {} );
    world.update( dt );
    world.activateLevel( 0 );
    world.update( dt );
    world.activateLevel( 1 );
    world.update( dt );
    world.activateLevel( 0 );
    const auto& active = world.activeLevel();
    check( near( active.state( b.id() ).m_transform.m_position.y, 0.F ),
           "read pending state" );
    check( near( active.previousState( a.id() ).m_transform.m_position.x, 0.F ),
           "old snapshot overwritten" );
    world.update( dt );
    check( near( active.state( b.id() ).m_transform.m_position.y, 1.F ),
           "wrong active level or buffer" );
    check( a.record().m_calls == 0 && b.record().m_calls == 0,
           "empty trigger batch" );
  }

  auto sceneSubmission() -> void
  {
    World world;
    SceneProbe empty;
    world.draw( empty );
    Level level;
    level.add( std::make_unique< Camera >(
        TransformState{ .m_position = { 0, 0, -4 } },
        Projection::Perspective ) );
    level.add( std::make_unique< Light >(
        LightSettings{ .m_type = LightType::Spot, .m_radius = 4.F } ) );
    EntityState hidden;
    hidden.m_appearance.m_visible = false;
    add( level, hidden );
    auto shape = cube( { 1, 0, 0 } );
    shape.m_transform.m_scale = { 3, 2, 1 };
    shape.m_transform.m_rotation = glm::angleAxis(
        std::numbers::pi_v< float > * .5F, glm::vec3{ 0, 1, 0 } );
    shape.m_geometry.m_collisionMesh.front().m_position.x = 1.F;
    add( level, shape );
    world.add( std::move( level ) );
    world.add( {} );
    world.draw( empty );
    check( empty.scene().cameras.empty(), "inactive level submitted" );
    world.activateLevel( 0 );
    world.update( dt );
    SceneProbe renderer;
    world.draw( renderer );
    const auto& scene = renderer.scene();
    check( scene.cameras.size() == 1 && scene.lights.size() == 1 &&
               scene.geometry.size() == 1 && scene.models.empty() &&
               near( scene.cameras.front().m_previous.m_transform.m_position.z,
                     -4.F ),
           "unexpected visible scene" );
    const auto& state = scene.geometry.front();
    const auto box =
        worldOrientedBox( state, state.m_geometry.m_collisionMesh.front() );
    check( near( box.m_center.x, 1.F ) && near( box.m_center.z, -3.F ) &&
               near( box.m_halfExtent.x, 1.5F ) &&
               near( box.m_axes[ 0 ].z, -1.F ),
           "wireframe differs from world box" );
    world.activateLevel( 1 );
    world.draw( empty );
    check( empty.scene().lights.empty(),
           "previous level submitted after switch" );
  }

  auto debugKeys() -> void
  {
    using engine::game::Event;
    using engine::game::EventType;
    using engine::game::Key;
    using engine::game::KeyAction;
    engine::DebugKeys keys;
    engine::renderer::PerformanceMetrics metrics;
    engine::renderer::CollisionDebug layers;
    engine::tools::InputProcessor processor;
    engine::tools::EventQueue events;
    const auto send = [ & ]( Key key, KeyAction action ) -> void
    {
      const Event event{ .m_key = key, .m_action = action };
      if ( !engine::consumeDebugKey( keys, event, metrics, layers ) )
        processor.process( event, events, 0. );
    };
    const auto tap = [ & ]( Key key ) -> void
    {
      send( key, KeyAction::Pressed );
      send( key, KeyAction::Released );
    };
    const auto expectTap = [ & ]( Key key ) -> void
    {
      Event event;
      for ( const auto action : { KeyAction::Pressed, KeyAction::Released } )
        check( events.pop( event ) && event.m_key == key &&
                   event.m_action == action,
               "unbound key swallowed or reordered" );
    };
    for ( const auto key : { Key::F1, Key::F5, Key::F6, Key::F7, Key::F8 } )
      tap( key );
    events.swapQueues();
    for ( const auto key : { Key::F1, Key::F5, Key::F6, Key::F7, Key::F8 } )
      expectTap( key );
    check( metrics.m_visible && !engine::renderer::anyEnabled( layers ),
           "debug bindings active by default" );

    keys = { .m_metrics = Key::F1,
             .m_maximum = Key::F5,
             .m_current = Key::F6,
             .m_natural = Key::F7,
             .m_mesh = Key::F8 };
    tap( Key::F5 );
    check( layers.m_maximum, "F5 maximum" );
    tap( Key::F6 );
    check( layers.m_current, "F6 current" );
    tap( Key::F7 );
    check( layers.m_natural, "F7 natural" );
    tap( Key::F8 );
    check( layers.m_mesh, "F8 mesh" );
    for ( const auto key : { Key::F5, Key::F6, Key::F7, Key::F5 } ) tap( key );
    check( layers.m_maximum && layers.m_mesh && !layers.m_natural &&
               !layers.m_current && metrics.m_visible,
           "debug layers not independent" );
    tap( Key::F1 );
    check( !metrics.m_visible && layers.m_mesh,
           "metrics changed debug layers" );
    events.swapQueues();
    Event event;
    check( !events.pop( event ), "debug key leaked into game inputs" );

    keys = { .m_current = Key::Left };
    send( Key::Right, KeyAction::Pressed );
    tap( Key::Left );
    send( Key::Right, KeyAction::Released );
    tap( Key::F6 );
    events.swapQueues();
    expectTap( Key::Right );
    expectTap( Key::F6 );
    check( layers.m_current && !events.pop( event ),
           "remapped debug key interfered with directional input" );
    for ( const auto type : { EventType::Gamepad, EventType::MouseMotion } )
      check(
          !engine::consumeDebugKey(
              keys, { .m_type = type, .m_key = Key::Left }, metrics, layers ),
          "non-key event consumed as a debug shortcut" );
  }

  auto headOn( bool reverse ) -> void
  {
    Level level;
    auto a = std::make_unique< Probe >( cube( { 0, 0, 0 } ) );
    auto b = std::make_unique< Probe >( cube( { 5, 0, 0 } ) );
    auto& peter = *a;
    auto& fritz = *b;
    move( peter, { 5, 0, 0 } );
    move( fritz, { -3, 0, 0 } );
    if ( reverse )
      std::swap( a, b );
    level.add( std::move( a ) );
    level.add( std::move( b ) );
    level.update( dt );
    check( near( level.state( peter.id() ).m_transform.m_position.x, 2.5F ) &&
               near( level.state( fritz.id() ).m_transform.m_position.x, 3.5F ),
           "relative motion" );
    for ( auto* e : { &peter, &fritz } )
      check( e->record().m_calls == 1 && e->record().m_messages.size() == 1,
             "contact repeated after correction" );
    const auto& p = peter.record().m_messages.front();
    const auto& f = fritz.record().m_messages.front();
    check( p.m_sourceId == fritz.id() && f.m_sourceId == peter.id() &&
               p.m_targetId == peter.id() && f.m_targetId == fritz.id(),
           "recipient" );
    check( near( p.m_fraction, .5F ) && p.m_fraction == f.m_fraction &&
               p.m_point == f.m_point && near( p.m_point.x, 3.F ) &&
               p.m_normal == -f.m_normal && p.m_normal.x < 0.F,
           "mirrored contact" );
  }

  auto inputTimes() -> void
  {
    using engine::game::Event;
    using engine::game::EventType;
    using engine::game::Key;
    using engine::game::KeyAction;
    engine::tools::InputProcessor processor;
    engine::tools::EventQueue events;
    const auto send = [ & ]( const Event& event ) -> void
    {
      processor.process( event, events, 1000.0 );
    };
    send( { .m_key = Key::Left,
            .m_action = KeyAction::Pressed,
            .m_timestampMs = 998.0 } );
    send( { .m_key = Key::Right,
            .m_action = KeyAction::Pressed,
            .m_timestampMs = 1004.5 } );
    send( { .m_key = Key::Right,
            .m_action = KeyAction::Released,
            .m_timestampMs = 1007.0 } );
    send( { .m_type = EventType::MouseMotion, .m_timestampMs = 1009.5 } );
    send( { .m_type = EventType::Gamepad, .m_timestampMs = 1023.0 } );
    events.swapQueues();
    // The second press releases Left and its release restores Left.
    Event event;
    for ( const double offset : { -2.0, 4.5, 4.5, 7.0, 7.0, 9.5, 23.0 } )
      check( events.pop( event ) && event.m_timestampMs == 1000.0 + offset &&
                 event.m_tickOffsetMs == offset,
             "lost input time or clamped tick offset" );
    check( !events.pop( event ), "unexpected input" );
  }

  auto sameTickResponse() -> void
  {
    Level level;
    auto state = cube( { 0, 0, 0 } );
    state.m_physics.m_mass = 2.F;
    state.m_physics.m_gravityEnabled = false;
    auto& mover = add( level, state );
    auto& wall = add( level, cube( { 2, 0, 0 } ) );
    mover.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      newState.physics().m_velocity.x = 200.F;
    };
    std::vector< engine::game::ParticleBatch::Instance > particles;
    mover.record().m_trigger =
        [ & ]( const std::vector< TriggerMessage >& messages,
               TriggerState newState ) -> void
    {
      check( messages.size() == 1 && near( messages.front().m_fraction, .25F ),
             "expected first impact after a quarter tick" );
      check( near( newState.m_transform.m_position.x, 1.F ) &&
                 near( newState.m_physics.m_velocity.x, 0.F ),
             "trigger before resolution" );
      check( near( level.state( mover.id() ).m_transform.m_position.x, 0.F ),
             "state published before trigger" );
      applyImpulse( newState.m_physics, messages.front().m_normal * 10.F );
      newState.m_appearance.m_opacity = .5F;
      particles.push_back( { .m_serial = 1,
                             .m_position = messages.front().m_point,
                             .m_size = { .1F, .1F },
                             .m_angle = 0.F,
                             .m_color = { 1.F, 1.F, 1.F, 1.F },
                             .m_textureId = engine::game::AssetId::None } );
    };
    wall.record().m_trigger = [ & ]( const std::vector< TriggerMessage >&,
                                     TriggerState ) -> void
    {
      const auto& start = level.state( mover.id() );
      check( near( start.m_physics.m_velocity.x, 0.F ) &&
                 near( start.m_appearance.m_opacity, 1.F ),
             "saw another recipient's pending changes" );
    };
    level.update( dt );
    SceneProbe renderer;
    level.draw( renderer );
    const auto& drawn = renderer.scene().geometry.at( 0 );
    check( near( drawn.m_transform.m_position.x, 1.F ) &&
               near( drawn.m_appearance.m_opacity, .5F ),
           "draw did not use collision and trigger results" );
    const auto& hit = level.state( mover.id() );
    check( near( hit.m_transform.m_position.x, 1.F ) &&
               near( hit.m_physics.m_velocity.x, -5.F ) &&
               near( hit.m_appearance.m_opacity, .5F ),
           "trigger response missing at publication" );
    check(
        particles.size() == 1 && near( particles.front().m_position.x, 1.5F ),
        "missing same-tick effect at contact point" );

    mover.record().m_update = [ & ]( const Level& view, UpdateState& ) -> void
    {
      const auto& start = view.state( mover.id() );
      check( near( start.m_physics.m_velocity.x, -5.F ),
             "recoil missing at tick start" );
    };
    level.update( dt );
    check( near( level.state( mover.id() ).m_transform.m_position.x, .9F ) &&
               near( level.previousState( mover.id() ).m_transform.m_position.x,
                     1.F ) &&
               mover.record().m_calls == 1,
           "late or repeated recoil" );
  }

  auto freeMotion() -> void
  {
    Level level;
    EntityState body;
    body.m_physics.m_mass = 2.F;
    body.m_physics.m_force.x = 100.F;
    applyImpulse( body.m_physics, { 4, 0, 0 } );
    body.m_physics.m_angularVelocity.z = std::numbers::pi_v< float >;
    auto& light = add( level, body );
    body.m_physics.m_mass = 4.F;
    body.m_physics.m_velocity = {};
    applyImpulse( body.m_physics, { 4, 0, 0 } );
    auto& heavy = add( level, body );
    body.m_physics.m_mass = 0.F;
    auto& fixed = add( level, body );
    for ( int i = 0; i < 50; ++i ) level.update( dt );
    const auto& a = level.state( light.id() );
    const auto& b = level.state( heavy.id() );
    check( near( a.m_transform.m_position.y, -4.905F ) &&
               near( b.m_transform.m_position.y, -4.905F ) &&
               near( a.m_physics.m_velocity.y, -9.81F ),
           "free fall should be independent of mass" );
    check( near( a.m_transform.m_position.x, 2.99F ) &&
               near( b.m_transform.m_position.x, 1.495F ) &&
               near( a.m_physics.m_velocity.x, 3.F ) &&
               near( b.m_physics.m_velocity.x, 1.5F ),
           "force lasted more than one step or impulse ignored mass" );
    check(
        near( std::abs( a.m_transform.m_rotation.z ), 1.F ) &&
            level.state( fixed.id() ).m_transform.m_position == glm::vec3{} &&
            level.state( fixed.id() ).m_transform.m_rotation ==
                body.m_transform.m_rotation,
        "angular motion or mass-zero opt-out" );
  }

  auto acceleratedImpact() -> void
  {
    // At constant acceleration from rest, a quarter of the speed is
    // reached after a quarter of the tick and 1/16 of the distance.
    Level level;
    level.setGravity( {} );
    constexpr float speed = 200.F / 3.6F;
    auto state = cube( { 0, 0, 0 } );
    state.m_physics.m_mass = 80.F;
    state.m_physics.m_acceleration.x = speed / static_cast< float >( dt );
    auto& mover = add( level, state );
    const float gap = .5F * speed * static_cast< float >( dt ) / 16.F;
    add( level, cube( { 1.F + gap, 0, 0 } ) );
    level.update( dt );
    const auto& hit = mover.record().m_messages.at( 0 );
    const auto& result = level.state( mover.id() );
    check( near( hit.m_fraction, .25F ) && near( hit.m_point.x, .5F + gap ) &&
               near( result.m_transform.m_position.x, gap ) &&
               near( result.m_physics.m_velocity.x, 0.F ),
           "accelerated impact was timed by distance instead of time" );
  }

  auto turnDuringTick() -> void
  {
    // The free path x(t) = 8t - 8t² would end back at x=0. It hits
    // x=1.5 at t=.25, stops and accelerates away for the remaining .75.
    Level level;
    auto state = cube( { 0, 0, 0 } );
    state.m_physics = { .m_velocity = { 400, 0, 0 },
                        .m_acceleration = { -40000, 0, 0 },
                        .m_mass = 1.F,
                        .m_gravityEnabled = false };
    auto& mover = add( level, state );
    add( level, cube( { 2.5F, 0, 0 } ) );
    level.update( dt );
    const auto& result = level.state( mover.id() );
    check( mover.record().m_messages.size() == 1 &&
               near( mover.record().m_messages.front().m_fraction, .25F ) &&
               near( result.m_transform.m_position.x, -3.F ) &&
               near( result.m_physics.m_velocity.x, -600.F ),
           "missed turn or incorrect remaining acceleration after impact" );
  }

  auto relativeAcceleration() -> void
  {
    // Both bodies accelerate and share the same fall. The initial gap of
    // one metre closes when 3t² + t² = 1, halfway through the tick.
    Level level;
    auto a = cube( { 0, 0, 0 } );
    auto b = cube( { 2, 0, 0 } );
    a.m_physics = { .m_acceleration = { 15000, 0, 0 }, .m_mass = 2.F };
    b.m_physics = { .m_acceleration = { -5000, 0, 0 }, .m_mass = 1.F };
    auto& left = add( level, a );
    auto& right = add( level, b );
    level.update( dt );
    const auto& hit = left.record().m_messages.at( 0 );
    check(
        near( hit.m_fraction, .5F ) && near( hit.m_point.x, 1.25F ) &&
            near( hit.m_point.y, -.0004905F ) &&
            near( level.state( left.id() ).m_transform.m_position.x, .75F ) &&
            near( level.state( right.id() ).m_transform.m_position.x, 1.75F ),
        "relative acceleration or common fall at contact" );
  }

  auto sustainedContact() -> void
  {
    Level level;
    // Away from the origin, rounded world positions lose sub-step precision.
    auto body = cube( { 199, 1.5F, 0 } );
    body.m_physics = { .m_velocity = { 0, 0, .5F },
                       .m_acceleration = { 50, 0, 0 },
                       .m_mass = 80.F };
    auto& mover = add( level, body );
    auto floor = cube( { 199, -.5F, 0 } );
    floor.m_geometry.m_collisionMesh.front().m_dimensions = { 20, 1, 20 };
    add( level, floor );
    auto wall = cube( { 201, 2, 0 } );
    wall.m_geometry.m_collisionMesh.front().m_dimensions = { 1, 4, 20 };
    auto& barrier = add( level, wall );
    for ( int i = 0; i < 100; ++i )
    {
      level.update( dt );
      if ( i < 25 )
        continue;
      const auto& result = level.state( mover.id() );
      check( near( result.m_transform.m_position.x, 200.F ) &&
                 near( result.m_transform.m_position.y, .5F ) &&
                 near( result.m_physics.m_velocity.x, 0.F ) &&
                 near( result.m_physics.m_velocity.y, 0.F ),
             "accumulated blocked motion or sank into floor" );
    }
    check( near( level.state( mover.id() ).m_transform.m_position.z, 1.F ),
           "lost tangential movement" );
    barrier.record().m_update = []( const Level&,
                                    UpdateState& newState ) -> void
    {
      newState.setCollisionMesh( {} );
    };
    level.update( dt );
    const auto& released = level.state( mover.id() );
    check( near( released.m_physics.m_velocity.x, 1.F ) &&
               near( released.m_transform.m_position.x, 200.01F ),
           "wall erased persistent acceleration or stored speed" );
  }

  auto changingSupport() -> void
  {
    Level level;
    auto floor = cube( { 0, -.5F, 0 } );
    floor.m_geometry.m_collisionMesh.front().m_dimensions = { 10, 1, 10 };
    auto& ground = add( level, floor );
    auto state = cube( { 0, .5F, 0 } );
    state.m_physics = { .m_velocity = { .5F, 0, 0 }, .m_mass = 2.F };
    auto& body = add( level, state );
    body.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      auto shape = newState.geometry().m_collisionMesh.front();
      shape.m_position.y = .02F - shape.m_position.y;
      newState.setCollisionShape( 0, shape );
    };
    body.record().m_trigger = []( const auto& messages,
                                  TriggerState newState ) -> void
    {
      check( messages.size() == 1 && messages.front().m_blocking &&
                 near( newState.m_transform.m_position.y, .5F ),
             "ground contact duplicated or delivered before pose correction" );
    };
    for ( int i = 0; i < 200; ++i )
    {
      level.update( dt );
      const auto& result = level.state( body.id() );
      const auto& shape = result.m_geometry.m_collisionMesh.front();
      check( result.m_transform.m_position.y + shape.m_position.y >= .49999F,
             "moving local shape sank into floor" );
      if ( i % 2 == 1 )
        check( near( result.m_physics.m_velocity.y, 0.F ),
               "pose correction generated a bounce" );
    }
    check( body.record().m_calls == 100 && ground.record().m_calls == 100 &&
               near( level.state( body.id() ).m_transform.m_position.x, 2.F ),
           "lost ground contact or tangential motion" );
    body.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      applyImpulse( newState.physics(), { 0, 4, 0 } );
    };
    level.update( dt );
    check( level.state( body.id() ).m_transform.m_position.y > .53F &&
               body.record().m_calls == 100,
           "could not jump away from corrected contact" );
    body.record().m_update = {};
    for ( int i = 0; i < 30; ++i ) level.update( dt );
    check( near( level.state( body.id() ).m_transform.m_position.y, .5F ),
           "failed to land after corrected contact" );
  }

  auto rotatedOverlap() -> void
  {
    Level level;
    const auto turn =
        glm::angleAxis( glm::radians( 30.F ), glm::vec3{ 0, 0, 1 } );
    const auto normal = turn * glm::vec3{ 1, 0, 0 };
    auto state = cube( {} );
    state.m_transform.m_rotation = turn;
    state.m_physics = { .m_mass = 1.F, .m_gravityEnabled = false };
    auto& light = add( level, state );
    state.m_transform.m_position = normal;
    state.m_physics.m_mass = 3.F;
    auto& heavy = add( level, state );
    light.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      auto shape = newState.geometry().m_collisionMesh.front();
      shape.m_position.x = .2F;
      newState.setCollisionShape( 0, shape );
    };
    level.update( dt );
    check( glm::length( level.state( light.id() ).m_transform.m_position +
                        .15F * normal ) < .0001F &&
               glm::length( level.state( heavy.id() ).m_transform.m_position -
                            1.05F * normal ) < .0001F &&
               light.record().m_messages.size() == 1 &&
               heavy.record().m_messages.size() == 1,
           "rotated pose correction did not follow normal and inverse mass" );
  }

  auto contactAfterCorrection( bool moving ) -> void
  {
    Level level;
    // A newly installed shape has no previous trajectory. Its overlap
    // must be separated at tick end, unlike a moving shape's swept hit.
    auto& wall = add( level, moving ? cube( {} ) : EntityState{} );
    wall.record().m_update = [ moving ]( const Level&,
                                         UpdateState& newState ) -> void
    {
      auto shape = cube( {} ).m_geometry.m_collisionMesh.front();
      shape.m_position.x = .1F;
      if ( moving )
        newState.setCollisionShape( 0, shape );
      else
        newState.setCollisionMesh( { shape } );
    };
    auto state = cube( { 1, 0, 0 } );
    state.m_physics = { .m_mass = 1.F, .m_gravityEnabled = false };
    auto& middle = add( level, state );
    // Both of the last body's boxes start outside the predicted path.
    state.m_transform.m_position.x = 2.04F;
    state.m_physics.m_mass = .25F;
    state.m_geometry.m_collisionMesh.push_back(
        { .m_position = { -.02F, 0, 0 } } );
    Entity::setCollisionShapeAttribute( state, 1,
                                        CollisionShapeAttribute::Solid, false );
    Entity::setCollisionShapeAttribute(
        state, 1, CollisionShapeAttribute::ReceiveContacts, true );
    auto& last = add( level, state );
    level.update( dt );
    check(
        near( level.state( wall.id() ).m_transform.m_position.x, 0.F ) &&
            near( level.state( middle.id() ).m_transform.m_position.x, 1.1F ) &&
            near( level.state( last.id() ).m_transform.m_position.x, 2.1F ),
        "correction missed a neighbor or blocked on a sensor" );
    const auto& contacts = last.record().m_messages;
    check( middle.record().m_calls == 1 &&
               middle.record().m_messages.size() == 3 && contacts.size() == 2 &&
               contacts[ 0 ].m_blocking != contacts[ 1 ].m_blocking,
           "lost or duplicated shape pairs after correction" );
    // A 10 cm push reaches the sensor after 2 cm and the solid after 4 cm.
    // Only separation of an existing overlap happens entirely at tick end.
    if ( moving )
      check( !contacts[ 0 ].m_blocking &&
                 near( contacts[ 0 ].m_fraction, .2F ) &&
                 near( contacts[ 1 ].m_fraction, .4F ),
             "pushed body missed the sensor or solid on its path" );
    else
      check( contacts[ 0 ].m_fraction == 1.F && contacts[ 1 ].m_fraction == 1.F,
             "assigned a path to a final overlap correction" );
  }

  auto abortedTrigger() -> void
  {
    Level level;
    auto& a = add( level, cube( { 0, 0, 0 } ) );
    auto& b = add( level, cube( { 2, 0, 0 } ) );
    move( a, { 3, 0, 0 } );
    a.record().m_trigger = []( const std::vector< TriggerMessage >&,
                               TriggerState newState ) -> void
    {
      newState.m_physics.m_acceleration.y = 5.F;
      newState.m_appearance.m_visible = false;
    };
    b.record().m_trigger = []( const std::vector< TriggerMessage >&,
                               TriggerState ) -> void
    {
      throw std::runtime_error( "abort trigger" );
    };
    bool failed = false;
    try
    {
      level.update( dt );
    }
    catch ( const std::runtime_error& )
    {
      failed = true;
    }
    const auto& published = level.state( a.id() );
    check( failed && a.record().m_calls == 1 &&
               published.m_appearance.m_visible &&
               near( published.m_transform.m_position.x, 0.F ) &&
               near( published.m_physics.m_acceleration.y, 0.F ),
           "partial trigger publication" );
    a.record().m_trigger = {};
    b.record().m_trigger = {};
    level.update( dt );
    check( level.state( a.id() ).m_appearance.m_visible &&
               near( level.state( a.id() ).m_transform.m_position.x, 1.F ) &&
               a.record().m_messages.size() == 1,
           "aborted trigger state leaked" );
  }

  auto swappedShapes() -> void
  {
    Level level;
    auto left = cube( { 0, 0, 0 } );
    auto& mesh = left.m_geometry.m_collisionMesh;
    mesh[ 0 ].m_position.y = -2.F;
    mesh.push_back( mesh.front() );
    mesh[ 1 ].m_position.y = 2.F;
    auto right = left;
    std::swap( right.m_geometry.m_collisionMesh[ 0 ],
               right.m_geometry.m_collisionMesh[ 1 ] );
    right.m_transform.m_position.x = 3.F;
    auto& peter = add( level, left );
    auto& fritz = add( level, right );
    move( peter, { 2, 0, 0 } );
    move( fritz, { -2, 0, 0 } );
    level.update( dt );
    for ( auto* e : { &peter, &fritz } )
    {
      auto& record = e->record();
      check( record.m_calls == 1 && record.m_messages.size() == 2,
             "lost or repeated distinct shape pairs" );
      for ( const auto& m : record.m_messages )
        check( m.m_sourceCollisionShapeId != m.m_targetCollisionShapeId,
               "incorrect shape pairing" );
      check( record.m_messages[ 0 ].m_targetCollisionShapeId !=
                 record.m_messages[ 1 ].m_targetCollisionShapeId,
             "duplicate shape" );
    }
  }

  auto coincidentShapes() -> void
  {
    Level level;
    auto body = cube( { 0, 0, 0 } );
    auto& mesh = body.m_geometry.m_collisionMesh;
    mesh.push_back( mesh.front() );
    auto& a = add( level, body );
    mesh.push_back( mesh.front() );
    body.m_transform.m_position.x = 3.F;
    auto& b = add( level, body );
    move( a, { 3, 0, 0 } );
    move( b, { -3, 0, 0 } );
    level.update( dt );
    std::array< std::array< unsigned, 3 >, 2 > counts{};
    for ( const auto& hit : a.record().m_messages )
    {
      ++counts.at( hit.m_targetCollisionShapeId )
            .at( hit.m_sourceCollisionShapeId );
      check( near( hit.m_point.x, 1.5F ), "coincident point" );
    }
    for ( const auto& row : counts )
      for ( const auto count : row )
        check( count == 1, "missing or duplicate member of 2 x 3 pairs" );
    check( a.record().m_calls == 1 && b.record().m_calls == 1 &&
               b.record().m_messages.size() == 6,
           "many-to-many batch" );
  }

  auto tickBoundary() -> void
  {
    Level level;
    auto& actor = add( level, cube( { 0, 0, 0 } ) );
    bool protectedState = false;
    bool protectedTick = false;
    actor.record().m_update = [ & ]( const Level& view,
                                     UpdateState& newState ) -> void
    {
      try
      {
        ( void )view.previousState( actor.id() );
      }
      catch ( const std::logic_error& )
      {
        protectedState = true;
      }
      try
      {
        level.update( dt );
      }
      catch ( const std::logic_error& )
      {
        protectedTick = true;
      }
      newState.setPosition( { 1.F, newState.transform().m_position.y,
                              newState.transform().m_position.z } );
      throw std::runtime_error( "abort" );
    };
    bool failed = false;
    try
    {
      level.update( dt );
    }
    catch ( const std::runtime_error& )
    {
      failed = true;
    }
    check( protectedState && protectedTick && failed &&
               near( level.state( actor.id() ).m_transform.m_position.x, 0.F ),
           "incomplete tick published" );
    bool discarded = false;
    try
    {
      ( void )level.previousState( actor.id() );
    }
    catch ( const std::logic_error& )
    {
      discarded = true;
    }
    check( discarded, "aborted changes exposed as previous state" );
    SceneProbe renderer;
    bool drawRejected = false;
    try
    {
      level.draw( renderer );
    }
    catch ( const std::logic_error& )
    {
      drawRejected = true;
    }
    check( drawRejected && renderer.scene().geometry.empty(),
           "aborted tick drawn" );
    move( actor, { 2, 0, 0 } );
    level.update( dt );
    check( near( level.state( actor.id() ).m_transform.m_position.x, 2.F ) &&
               near( level.previousState( actor.id() ).m_transform.m_position.x,
                     0.F ),
           "recovery after abort" );
  }

  auto wallAndCrossing() -> void
  {
    Level level;
    auto& mover = add( level, cube( { 0, 0, 0 }, .2F ) );
    move( mover, { 10, 0, 0 } );
    auto wall = cube( { 2, 0, 0 } );
    wall.m_geometry.m_collisionMesh[ 0 ].m_dimensions = { .08F, 4, 4 };
    auto& barrier = add( level, wall );
    auto& behind = add( level, cube( { 4, 0, 0 }, .2F ) );
    auto& crossing = add( level, cube( { 1.86F, 3, 0 }, .2F ) );
    move( crossing, { 0, -4, 0 } );
    level.update( dt );
    check( near( level.state( mover.id() ).m_transform.m_position.x, 1.86F ),
           "thin wall" );
    check( near( level.state( crossing.id() ).m_transform.m_position.y, .2F ),
           "missed crossing after stop" );
    auto& hits = mover.record().m_messages;
    check( behind.record().m_calls == 0 && mover.record().m_calls == 1 &&
               hits.size() == 2,
           "stale path or duplicate" );
    check( hits[ 0 ].m_sourceId == barrier.id() &&
               hits[ 1 ].m_sourceId == crossing.id() &&
               hits[ 0 ].m_fraction < hits[ 1 ].m_fraction,
           "chronological delivery" );
  }

  auto contactRecipients() -> void
  {
    using enum CollisionShapeAttribute;
    // A silent wall still stops movement and shields the target behind it.
    for ( const bool listen : { false, true } )
    {
      Level level;
      EntityState state;
      state.m_geometry.m_collisionMesh.emplace_back();
      auto& actor = add( level, state );
      state.m_transform.m_position.x = 2.F;
      auto& wall = add( level, state );
      auto& behind = add( level, cube( { 4, 0, 0 } ) );
      actor.record().m_update = [ listen ]( const Level&,
                                            UpdateState& newState ) -> void
      {
        if ( listen )
          Entity::setCollisionShapeAttribute( newState, 0, ReceiveContacts,
                                              true );
        newState.setPosition( { 5.F, newState.transform().m_position.y,
                                newState.transform().m_position.z } );
      };
      level.update( dt );
      check( near( level.state( actor.id() ).m_transform.m_position.x, 1.F ) &&
                 wall.record().m_calls == 0 && behind.record().m_calls == 0,
             "solid shapes must block without subscribing to contacts" );
      const auto& hits = actor.record().m_messages;
      check( listen ? actor.record().m_calls == 1 && hits.size() == 1 &&
                          hits.front().m_sourceId == wall.id() &&
                          hits.front().m_blocking
                    : actor.record().m_calls == 0,
             "contact reception must be opt-in for each side" );
    }

    // Only the second sensor shape listens. The moving actor passes through.
    Level level;
    EntityState state;
    state.m_geometry.m_collisionMesh.emplace_back();
    auto& actor = add( level, state );
    state.m_transform.m_position.x = 2.F;
    state.m_geometry.m_collisionMesh.emplace_back();
    Entity::setAllCollisionShapesAttribute( state, Solid, false );
    Entity::setCollisionShapeAttribute( state, 1, ReceiveContacts, true );
    auto& sensor = add( level, state );
    move( actor, { 4, 0, 0 } );
    level.update( dt );
    const auto& hits = sensor.record().m_messages;
    check( sensor.record().m_calls == 1 && hits.size() == 1 &&
               hits.front().m_sourceId == actor.id() &&
               hits.front().m_targetCollisionShapeId == 1 &&
               !hits.front().m_blocking && actor.record().m_calls == 0 &&
               near( level.state( actor.id() ).m_transform.m_position.x, 4.F ),
           "contact delivery ignored the receiving shape" );
  }

  auto sensors() -> void
  {
    Level level;
    auto state = cube( { 0, 0, 0 }, .2F );
    Entity::setAllCollisionShapesAttribute(
        state, CollisionShapeAttribute::Solid, false );
    auto& actor = add( level, state );
    for ( const float x : { 3.F, 1.F, 2.F } )
      add( level, cube( { x, 0, 0 }, .2F ) );
    move( actor, { 4, 0, 0 } );
    level.update( dt );
    const auto& result = actor.record();
    check( result.m_calls == 1 && result.m_messages.size() == 3 &&
               near( level.state( actor.id() ).m_transform.m_position.x, 4.F ),
           "three sources in one batch" );
    check( std::ranges::is_sorted( result.m_messages, {},
                                   &TriggerMessage::m_fraction ),
           "sensor order" );
    move( actor, { -4, 0, 0 } );
    level.update( dt );
    check( result.m_calls == 2 && result.m_messages.size() == 3,
           "pair suppression leaked into next tick" );
  }

  auto changingGeometry() -> void
  {
    Level level;
    auto state = cube( { 0, 0, 0 }, .2F );
    state.m_geometry.m_collisionMesh[ 0 ].m_position.x = 2.F;
    auto& rotor = add( level, state );
    constexpr float mid = std::numbers::sqrt2_v< float >;
    auto& obstacle = add( level, cube( { mid, mid, 0 }, .2F ) );
    rotor.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      newState.setRotation(
          glm::angleAxis( glm::radians( 90.F ), glm::vec3{ 0, 0, 1 } ) );
    };
    level.update( dt );
    check( obstacle.record().m_calls == 1, "rotation between endpoints" );
    rotor.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      newState.setCollisionMesh( {} );
    };
    move( obstacle, { -mid, 2.F - mid, 0 } );
    level.update( dt );
    check( obstacle.record().m_calls == 1 &&
               level.state( rotor.id() ).m_geometry.m_collisionMesh.empty() &&
               level.previousState( rotor.id() )
                       .m_geometry.m_collisionMesh.size() == 1,
           "removed shape or shared mesh" );
  }

  auto modelLocalIds() -> void
  {
    using engine::game::AssetId;
    using engine::game::Model;
    Model::Data duplicates;
    duplicates.m_animations = { { .m_name = "idle" }, { .m_name = "idle" } };
    const Model ambiguous{ AssetId::None, std::move( duplicates ) };
    for ( const auto* name : { "absent", "idle", "" } )
    {
      bool rejected = false;
      try
      {
        static_cast< void >( ambiguous.getAnimationIdByName( name ) );
      }
      catch ( const std::invalid_argument& )
      {
        rejected = true;
      }
      check( rejected, "invalid clip name silently selected an ID" );
    }

    for ( const bool reverse : { false, true } )
    {
      Model::Data data;
      data.m_bones.resize( 2 );
      data.m_bones[ 0 ].m_name = "joint";
      data.m_bones[ 1 ].m_name = "other";
      data.m_animations = { { .m_name = "idle", .m_duration = 1.F },
                            { .m_name = "move", .m_duration = 1.F } };
      data.m_collisionMeshTemplate = {
          { .m_name = "side", .m_size = glm::vec3{ 1.F } },
          { .m_name = "top", .m_size = glm::vec3{ 1.F } } };
      if ( reverse )
      {
        std::ranges::reverse( data.m_bones );
        std::ranges::reverse( data.m_animations );
        std::ranges::reverse( data.m_collisionMeshTemplate );
      }
      const auto model =
          std::make_shared< const Model >( AssetId::None, std::move( data ) );
      const auto side = model->getCollisionShapeIdByName( "side" );
      const auto top = model->getCollisionShapeIdByName( "top" );
      const auto moveId = model->getAnimationIdByName( "move" );
      auto initial = ModelEntity::initialState(
          *model, AnimationState{ .m_clipIndex = moveId, .m_speed = 2.F } );
      using enum CollisionShapeAttribute;
      Entity::setAllCollisionShapesAttribute( initial, Hurtbox, true );
      Entity::setCollisionShapeAttribute( initial, side, Walkable, false );
      auto first =
          std::make_unique< ModelEntity >( model, std::move( initial ) );
      auto second = std::make_unique< ModelEntity >( model );
      check( side == ( reverse ? 1U : 0U ) &&
                 first->getCollisionShapeIdByName( "side" ) == side &&
                 first->getBoneIdByName( "joint" ) == side &&
                 first->getAnimationIdByName( "move" ) == moveId &&
                 moveId == ( reverse ? 0U : 1U ),
             "name lookup ignored local record order" );
      const auto id = first->id();
      const auto other = second->id();
      Level level;
      if ( reverse )
        level.update( dt );  // Both buffer indices can be current on insertion.
      level.add( std::move( first ) );
      level.add( std::move( second ) );
      const auto& start = level.state( id ).m_geometry.m_collisionMesh;
      const auto& previous =
          level.previousState( id ).m_geometry.m_collisionMesh;
      check( start.data() != previous.data() &&
                 start.at( side ).m_attributes ==
                     previous.at( side ).m_attributes &&
                 !hasCollisionShapeAttribute( start.at( side ), Walkable ),
             "unequal or shared initial buffers" );
      level.update( dt );
      const auto& current = level.state( id );
      const auto& before = level.previousState( id );
      const auto& shapes = current.m_geometry.m_collisionMesh;
      const auto& unmodified =
          level.state( other ).m_geometry.m_collisionMesh.at( side );
      check( current.m_animation && before.m_animation &&
                 current.m_animation->m_clipIndex == moveId &&
                 near( current.m_animation->m_timeSeconds, .04F ) &&
                 near( before.m_animation->m_timeSeconds, 0.F ) &&
                 !hasCollisionShapeAttribute( shapes.at( side ), Walkable ) &&
                 hasCollisionShapeAttribute( shapes.at( top ), Walkable ) &&
                 hasCollisionShapeAttribute( shapes.at( side ), Hurtbox ) &&
                 hasCollisionShapeAttribute( shapes.at( top ), Hurtbox ) &&
                 hasCollisionShapeAttribute( unmodified, Solid ) &&
                 hasCollisionShapeAttribute( unmodified, Walkable ) &&
                 !hasCollisionShapeAttribute( unmodified, ReceiveContacts ) &&
                 !hasCollisionShapeAttribute( unmodified, Hitbox ) &&
                 !hasCollisionShapeAttribute( unmodified, Hurtbox ) &&
                 !level.state( other ).m_animation,
             "instance configuration leaked or lost during animation" );
    }
  }

  auto contextualTriggers() -> void
  {
    Level level;
    auto& a = add( level, cube( {} ) );
    auto& b = add( level, cube( { 1, 0, 0 } ) );
    auto& observer = add( level, {} );
    a.record().m_update = [ & ]( const Level& world,
                                 UpdateState& state ) -> void
    {
      Entity::setCollisionShapeContext( state, 0, 23 );
      Entity::setCollisionShapeAttribute(
          state, 0, CollisionShapeAttribute::Hitbox, true );
      world.sendTriggerMessage( b.id(), 42 );
      world.sendTriggerMessage( observer.id(), 43 );
    };
    b.record().m_update = []( const Level&, UpdateState& state ) -> void
    {
      Entity::setCollisionShapeContext( state, 0, 17 );
    };
    level.update( dt );
    const auto& batch = b.record().m_messages;
    check( b.record().m_calls == 1 && batch.size() == 2 &&
               batch.front().m_type == TriggerType::Signal &&
               batch.front().m_sourceId == a.id() &&
               batch.front().m_contextId == 42 &&
               batch.back().m_type == TriggerType::Contact &&
               batch.back().m_contextId == 23 &&
               batch.back().m_sourceAttributes.at( static_cast< std::size_t >(
                   CollisionShapeAttribute::Hitbox ) ) &&
               a.record().m_messages.at( 0 ).m_contextId == 17 &&
               level.previousState( a.id() )
                       .m_geometry.m_collisionMesh.at( 0 )
                       .m_contextId == 0,
           "lost context, wrong source buffer or split trigger batch" );
    check( observer.record().m_messages.at( 0 ).m_contextId == 43,
           "signal to entity without mesh lost" );
    a.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      Entity::setCollisionShapeContext( newState, 0, {} );
    };
    level.update( dt );
    check( observer.record().m_calls == 1 && batch.size() == 1 &&
               batch.front().m_contextId == 0,
           "signal replay or stale context" );
  }

  auto stationaryContacts() -> void
  {
    Level level;
    auto& wall = add( level, cube( { 2.F, 0, 0 } ) );
    auto& behind = add( level, cube( { 2.5F, 0, 0 } ) );
    level.update( dt );
    check( wall.record().m_calls == 0 && behind.record().m_calls == 0,
           "two unchanged shapes initiated a collision" );
    auto& actor = add( level, cube( {} ) );
    move( actor, { 4.F, 0, 0 } );
    level.update( dt );
    const auto& contacts = actor.record().m_messages;
    check( near( level.state( actor.id() ).m_transform.m_position.x, 1.F ) &&
               contacts.size() == 1 &&
               contacts.front().m_sourceId == wall.id() &&
               wall.record().m_messages.size() == 1 &&
               wall.record().m_messages.front().m_sourceId == actor.id() &&
               behind.record().m_calls == 0,
           "lost a reachable contact or reported one behind a wall" );
    actor.record().m_update = []( const Level&, UpdateState& state ) -> void
    {
      state.setTransform( state.transform() );
      state.setCollisionShape( 0, state.geometry().m_collisionMesh.front() );
      state.setCollisionMesh( state.geometry().m_collisionMesh );
      state.setGeometry( state.geometry() );
      state.setUpdatePolicy( UpdatePolicy::Always );
      state.appearance().m_castsShadow = true;
    };
    level.update( dt );
    check( actor.record().m_calls == 1 && wall.record().m_calls == 1 &&
               behind.record().m_calls == 0,
           "resting contacts replayed after movement stopped" );
  }

  auto crossingOutsideStartCells() -> void
  {
    Level level;
    auto& left = add( level, cube( { -10, 0, 0 } ) );
    auto& right = add( level, cube( { 10, 0, 0 } ) );
    move( left, { 11, 0, 0 } );
    move( right, { -11, 0, 0 } );
    level.update( dt );
    check(
        near( level.state( left.id() ).m_transform.m_position.x, -.5F ) &&
            near( level.state( right.id() ).m_transform.m_position.x, .5F ) &&
            left.record().m_messages.size() == 1 &&
            right.record().m_messages.size() == 1,
        "paths met between cells but neither reached the other's start" );
  }

  auto pushedIntoNewCell() -> void
  {
    Level level;
    auto& arm = add( level, cube( { 2.45F, 0, 0 } ) );
    arm.record().m_update = []( const Level&, UpdateState& state ) -> void
    {
      auto shape = state.geometry().m_collisionMesh.front();
      shape.m_position.x = .2F;
      state.setCollisionShape( 0, shape );
    };
    auto box = cube( { 3.45F, 0, 0 } );
    box.m_physics = { .m_mass = 1.F, .m_gravityEnabled = false };
    auto& crate = add( level, box );
    // The crate initially ends at x=3.95. Only the push reaches cell x>=4.
    auto sensor = cube( { 4.55F, 0, 0 } );
    Entity::setCollisionShapeAttribute( sensor, 0,
                                        CollisionShapeAttribute::Solid, false );
    auto& end = add( level, sensor );
    auto& from =
        add( level,
             EntityState{ .m_transform = { .m_position = { 4.1F, 0, -2 } } } );
    auto& to = add(
        level, EntityState{ .m_transform = { .m_position = { 4.1F, 0, 2 } } } );
    check( level.hasLineOfSight( from.id(), to.id() ),
           "crate shifted before update" );
    level.update( dt );
    check(
        near( level.state( crate.id() ).m_transform.m_position.x, 3.65F ) &&
            end.record().m_messages.size() == 1 &&
            near( end.record().m_messages.front().m_fraction, .5F ) &&
            !level.hasLineOfSight( from.id(), to.id() ),
        "push failed to query a new neighbour or publish the displaced body" );
    level.update( dt );
    check( near( level.state( crate.id() ).m_transform.m_position.x, 3.65F ),
           "a solver-only displacement was lost at the next swap" );
  }

  auto projectedTargets() -> void
  {
    const TransformState pose{ .m_position = { 2.F, 0.F, 0.F } };
    for ( const auto lens : { Projection::Orthographic, Projection::Perspective,
                              Projection::Telephoto } )
    {
      const Camera camera( pose, lens );
      const auto centre = camera.project( pose, { 2, 0, 10 }, 2.F );
      const auto corner = camera.project( pose, { 1, 1, 10 }, 2.F );
      check( centre && near( centre->x, .5F ) && near( centre->y, .5F ) &&
                 corner && corner->x > .5F &&
                 near( 2.F * ( corner->x - .5F ), .5F - corner->y ),
             "incorrect projection or aspect ratio" );
      check( !camera.project( pose, { 2, 0, -10 }, 2.F ) &&
                 !camera.project( pose, { 40, 0, 10 }, 2.F ),
             "projected a target outside the camera view" );
    }
  }

  auto sightAndSignals() -> void
  {
    {
      Level reflected;
      auto& left = add( reflected, cube( { 1.6F, 0.F, -3.F } ) );
      auto& right = add( reflected, cube( { 1.6F, 0.F, 3.F } ) );
      auto blocker = cube( {} );
      blocker.m_transform.m_scale = { 1.F, 1.F, -1.F };
      auto& shape = blocker.m_geometry.m_collisionMesh.front();
      shape.m_dimensions = { 2.F, .1F, 2.F };
      shape.m_rotation.y = .3926991F;
      add( reflected, std::move( blocker ) );
      check( !reflected.hasLineOfSight( left.id(), right.id() ),
             "reflected rotated wall failed to occlude" );
    }
    Level level;
    auto& a = add( level, cube( { 1, 0, 0 } ) );
    auto& b = add( level, cube( { 5, 0, 0 } ) );
    add( level, cube( { 3, 2, 0 } ) );
    check( level.hasLineOfSight( a.id(), b.id() ),
           "parallel off-axis box blocks sight" );
    auto rotated = cube( { 3, 0, .8F } );
    rotated.m_geometry.m_collisionMesh.front().m_dimensions = { 3, 1, .1F };
    rotated.m_transform.m_rotation =
        glm::angleAxis( .8F, glm::vec3{ 0, 1, 0 } );
    auto& wall = add( level, std::move( rotated ) );
    check( !level.hasLineOfSight( a.id(), b.id() ),
           "rotated wall failed to occlude" );
    wall.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      Entity::setAllCollisionShapesAttribute(
          newState, CollisionShapeAttribute::Solid, false );
    };
    b.record().m_update = [ & ]( const Level& view, UpdateState& ) -> void
    {
      check( !view.hasLineOfSight( a.id(), b.id() ),
             "line of sight used a pending state" );
    };
    level.update( dt );
    check( level.hasLineOfSight( b.id(), a.id() ),
           "non-solid sensor obstructed sight" );
    bool refused{};
    try
    {
      level.sendTriggerMessage( b.id(), 42 );
    }
    catch ( const std::logic_error& )
    {
      refused = true;
    }
    check( refused, "signal sent without a sender" );
  }

  auto attachmentSweep() -> void
  {
    using engine::game::AssetId;
    using engine::game::Model;
    Model::Data carrier;
    carrier.m_bones.resize( 1 );
    carrier.m_bones.front().m_name = "socket";
    carrier.m_collisionMeshTemplate.push_back(
        { .m_name = "hand", .m_boneIndex = 0, .m_size = glm::vec3{ .1F } } );
    carrier.m_animations.push_back(
        { .m_name = "sweep",
          .m_tracks = {
              { .m_boneIndex = 0,
                .m_path = engine::game::AnimationPath::Translation,
                .m_times = { 0.F, .02F, .04F },
                .m_values = {
                    { -2, 0, 0, 0 }, { 2, 0, 0, 0 }, { -2, 0, 0, 0 } } } } } );
    Model::Data tool;
    tool.m_collisionMeshTemplate.push_back( { .m_name = "tip",
                                              .m_center = { 0, 1, 0 },
                                              .m_size = glm::vec3{ .1F } } );
    class Carrier final : public ModelEntity
    {
      std::shared_ptr< const Model > m_tool;

    public:
      Carrier( std::shared_ptr< const Model > model,
               std::shared_ptr< const Model > tool )
          : ModelEntity{ std::move( model ), TransformState{},
                         AnimationState{ .m_repeat = false } },
            m_tool{ std::move( tool ) }
      {
      }

    protected:
      auto update( double seconds, const Level& level,
                   const EntityState& oldState, UpdateState& newState )
          -> void override
      {
        if ( newState.geometry().m_attachments.empty() )
        {
          const auto& item =
              attachModel( newState, getBoneIdByName( "socket" ), m_tool, {} );
          const auto tip = getCollisionShapeIdByName( item, "tip" );
          setCollisionShapeContext( newState, tip, 79 );
        }
        ModelEntity::update( seconds, level, oldState, newState );
      }
    };
    Level level;
    auto actor = std::make_unique< Carrier >(
        std::make_shared< const Model >( AssetId::None, std::move( carrier ) ),
        std::make_shared< const Model >( AssetId::None, std::move( tool ) ) );
    const auto id = actor->id();
    level.add( std::move( actor ) );
    auto& handTarget = add( level, cube( { 0, 0, 0 }, .2F ) );
    auto& toolTarget = add( level, cube( { 0, 1, 0 }, .2F ) );
    level.update( dt );
    check( handTarget.record().m_calls == 1 && toolTarget.record().m_calls == 0,
           "mount lost the hand sweep or invented a previous weapon" );
    level.update( dt );
    const auto& hits = toolTarget.record().m_messages;
    check( hits.size() == 1 && hits.front().m_sourceId == id &&
               hits.front().m_sourceCollisionShapeId == 1 &&
               hits.front().m_contextId == 79 && !hits.front().m_blocking,
           "attached tool lost its owner, context or shape identity" );
    const auto& previous = level.previousState( id ).m_geometry;
    const auto& current = level.state( id ).m_geometry;
    check( near( previous.m_collisionMesh.back().m_position.x, 2.F ) &&
               near( current.m_collisionMesh.back().m_position.x, -2.F ),
           "tool pose corrupted old state" );

    SceneProbe probe;
    level.draw( probe );
    const auto& models = probe.scene().models;
    check( models.size() == 2 &&
               near( models[ 1 ].m_previous.m_transform.m_position.x, 2.F ) &&
               near( models[ 1 ].m_current.m_transform.m_position.x, -2.F ),
           "weapon transform did not survive draw()" );
  }

  auto tickAttributes() -> void
  {
    using enum CollisionShapeAttribute;
    Level level;
    auto& actor = add( level, cube( { 0, 0, 0 } ) );
    auto& wall = add( level, cube( { 2, 0, 0 } ) );
    actor.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      Entity::setAllCollisionShapesAttribute( newState, Solid, false );
      Entity::setCollisionShapeAttribute( newState, 0, Hitbox, true );
      newState.setPosition( { 4.F, newState.transform().m_position.y,
                              newState.transform().m_position.z } );
    };
    actor.record().m_trigger =
        [ & ]( const std::vector< TriggerMessage >& messages,
               TriggerState state ) -> void
    {
      const auto& oldState =
          level.state( actor.id() ).m_geometry.m_collisionMesh.front();
      const auto& resolved = state.m_geometry.m_collisionMesh.front();
      check( messages.size() == 1 && !messages.front().m_blocking &&
                 hasCollisionShapeAttribute( oldState, Solid ) &&
                 !hasCollisionShapeAttribute( oldState, Hitbox ) &&
                 !hasCollisionShapeAttribute( resolved, Solid ) &&
                 hasCollisionShapeAttribute( resolved, Hitbox ),
             "trigger attributes did not respect the tick boundary" );
    };
    level.update( dt );
    check( actor.record().m_calls == 1 && wall.record().m_calls == 1 &&
               !wall.record().m_messages.front().m_blocking &&
               near( level.state( actor.id() ).m_transform.m_position.x, 4.F ),
           "blocking change ignored in current tick" );
    actor.record().m_trigger = {};
    actor.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      Entity::setCollisionShapeAttribute( newState, 0, Solid, true );
      newState.setPosition( { 0.F, newState.transform().m_position.y,
                              newState.transform().m_position.z } );
    };
    level.update( dt );
    const auto& oldState =
        level.previousState( actor.id() ).m_geometry.m_collisionMesh.front();
    const auto& current =
        level.state( actor.id() ).m_geometry.m_collisionMesh.front();
    check( !hasCollisionShapeAttribute( oldState, Solid ) &&
               hasCollisionShapeAttribute( current, Solid ) &&
               hasCollisionShapeAttribute( current, Hitbox ) &&
               actor.record().m_calls == 2 &&
               actor.record().m_messages.front().m_blocking &&
               near( level.state( actor.id() ).m_transform.m_position.x, 3.F ),
           "buffer swap lost an attribute or failed to restore blocking" );
  }

  auto nonWalkableSide( bool actorWalkable ) -> void
  {
    for ( const bool walkable : { false, true } )
    {
      Level level;
      auto slope = cube( { 0.F, 0.F, 0.F } );
      auto& side = slope.m_geometry.m_collisionMesh.front();
      side.m_dimensions = { 1.F, 8.F, 4.F };
      side.m_rotation.z = -.35F;
      Entity::setAllCollisionShapesAttribute(
          slope, CollisionShapeAttribute::Walkable, walkable );
      add( level, slope );
      auto initial = cube( { -2.F, 0.F, 0.F } );
      Entity::setAllCollisionShapesAttribute(
          initial, CollisionShapeAttribute::Walkable, actorWalkable );
      auto& actor = add( level, initial );
      move( actor, { 2.F, 0.F, .25F } );
      level.update( dt );
      const auto& after = level.state( actor.id() );
      const auto& contacts = actor.record().m_messages;
      check( contacts.size() == 1 && contacts.front().m_normal.y > .3F &&
                 contacts.front().m_blocking,
             "walkability changed contact geometry" );
      check( near( after.m_transform.m_position.z, .25F ) &&
                 after.m_transform.m_position.x < 0.F,
             "lost wall slide or crossed obstacle" );
      if ( walkable )
        check( after.m_transform.m_position.y > .1F,
               "walkable incline blocked" );
      else
        check( near( after.m_transform.m_position.y, 0.F ) &&
                   near( after.m_physics.m_velocity.y, 0.F ),
               "side contact converted forward speed into climbing" );
    }

    Level level;
    auto ledge = cube( { 0, 0, 0 } );
    Entity::setAllCollisionShapesAttribute(
        ledge, CollisionShapeAttribute::Walkable, false );
    add( level, ledge );
    auto body = cube( { 0, 2, 0 } );
    Entity::setAllCollisionShapesAttribute(
        body, CollisionShapeAttribute::Walkable, actorWalkable );
    body.m_physics.m_mass = 1.F;
    body.m_physics.m_velocity.y = -60.F;
    auto& falling = add( level, body );
    level.update( dt );
    level.update( dt );
    check( near( level.state( falling.id() ).m_transform.m_position.y, 1.F ) &&
               near( level.state( falling.id() ).m_physics.m_velocity.y, 0.F ),
           "non-walkable obstacle lost top support" );
  }

  auto nonWalkableBodyOnGround() -> void
  {
    Level level;
    auto ground = cube( { 0, -.5F, 0 } );
    ground.m_geometry.m_collisionMesh.front().m_dimensions = { 20, 1, 20 };
    add( level, ground );

    // The initial pose already puts the foot slightly inside the ground.
    auto body = cube( { 1.F, .4998F, 0.F } );
    body.m_physics = { .m_velocity = { 1, 0, 0 }, .m_mass = 1.F };
    Entity::setAllCollisionShapesAttribute(
        body, CollisionShapeAttribute::Walkable, false );
    auto& actor = add( level, body );
    level.update( dt );
    const auto& after = level.state( actor.id() );
    const auto point = after.m_transform.m_position;
    check( near( point.x, 1.02F ) && near( point.y, .5F ) &&
               near( point.z, 0.F ) &&
               near( after.m_physics.m_velocity.y, 0.F ) &&
               actor.record().m_messages.size() == 1 &&
               near( actor.record().m_messages.front().m_normal.y, 1.F ),
           "non-walkable body lost ground support or moved sideways" );
  }

  auto nonWalkablePose() -> void
  {
    Level level;
    auto ledge = cube( { 0, 0, 0 } );
    Entity::setAllCollisionShapesAttribute(
        ledge, CollisionShapeAttribute::Walkable, false );
    add( level, ledge );
    auto body = cube( { -1.1F, .9F, 0.F } );
    body.m_physics.m_mass = 1.F;
    body.m_physics.m_gravityEnabled = false;
    body.m_physics.m_velocity.y = 1.F;
    auto& moving = add( level, body );
    // A pose change pushes the shape into the ledge during a jump.
    moving.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      auto shape = newState.geometry().m_collisionMesh.front();
      shape.m_position.x = .4F;
      newState.setCollisionShape( 0, shape );
    };
    level.update( dt );
    const auto& after = level.state( moving.id() );
    check( near( after.m_transform.m_position.x, -1.4F ) &&
               near( after.m_transform.m_position.y, .92F ) &&
               near( after.m_physics.m_velocity.y, 1.F ) &&
               moving.record().m_messages.size() == 1,
           "side correction changed jump motion or duplicated a contact" );
  }

  auto animationOnly() -> void
  {
    using engine::game::AnimationPath;
    using engine::game::AssetId;
    using engine::game::Model;
    Model::Data data;
    data.m_bones.resize( 2 );
    data.m_bones[ 1 ].m_parentIndex = 0;
    data.m_collisionMeshTemplate.push_back(
        { .m_name = "tip", .m_boneIndex = 1, .m_size = glm::vec3{ .1F } } );
    data.m_animations.push_back(
        { .m_name = "sweep",
          .m_tracks = {
              { .m_boneIndex = 0,
                .m_path = AnimationPath::Translation,
                .m_times = { 0.F, .02F },
                .m_values = { { -2, 0, 0, 0 }, { 2, 0, 0, 0 } } } } } );
    const auto model =
        std::make_shared< const Model >( AssetId::None, std::move( data ) );
    Level level;
    auto source = std::make_unique< ModelEntity >(
        model, TransformState{}, AnimationState{ .m_repeat = false } );
    const auto id = source->id();
    level.add( std::move( source ) );
    auto& target = add( level, cube( { 0, 0, 0 }, .2F ) );
    level.update( dt );
    check( target.record().m_calls == 1 &&
               target.record().m_messages.size() == 1 &&
               target.record().m_messages.front().m_sourceId == id,
           "bone-only motion" );
    const auto& before = level.previousState( id );
    const auto& after = level.state( id );
    check(
        before.m_transform.m_position == after.m_transform.m_position &&
            near( before.m_geometry.m_collisionMesh.at( 0 ).m_position.x,
                  -2.F ) &&
            near( after.m_geometry.m_collisionMesh.at( 0 ).m_position.x, 2.F ),
        "pose buffers" );
    SceneProbe renderer;
    level.draw( renderer );
    const auto& pair = renderer.scene().models.at( 0 );
    check(
        before.m_animation && after.m_animation &&
            pair.m_previous.m_bones.data() ==
                before.m_animation->m_pose.data() &&
            pair.m_current.m_bones.data() == after.m_animation->m_pose.data() &&
            pair.m_previous.m_bones.size() == 2 &&
            pair.m_current.m_bones.size() == 2 &&
            near( pair.m_previous.m_bones.front().m_translation.x, -2.F ) &&
            near( pair.m_current.m_bones.front().m_translation.x, 2.F ),
        "renderer did not receive published bone poses" );
    level.update( dt );
    check( target.record().m_calls == 1, "finished clip repeated" );
  }

  auto boneTranslation() -> void
  {
    using engine::game::AnimationPath;
    using engine::game::AssetId;
    using engine::game::Model;
    Model::Data data;
    data.m_bones.resize( 1 );
    data.m_collisionMeshTemplate.push_back(
        { .m_name = "arm", .m_boneIndex = 0, .m_size = glm::vec3{ .1F } } );
    data.m_animations.push_back(
        { .m_name = "strike",
          .m_tracks = {
              { .m_boneIndex = 0,
                .m_path = AnimationPath::Translation,
                .m_times = { 0.F, .02F },
                .m_values = { { -.18F, 0, 0, 0 }, { .18F, 0, 0, 0 } } } } } );
    const auto model =
        std::make_shared< const Model >( AssetId::None, std::move( data ) );
    for ( const bool solid : { true, false } )
    {
      Level level;
      auto arm = std::make_unique< ModelEntity >(
          model, TransformState{}, AnimationState{ .m_repeat = false } );
      const auto id = arm->id();
      level.add( std::move( arm ) );
      auto body = cube( {}, .2F );
      body.m_physics = { .m_mass = 80.F, .m_gravityEnabled = false };
      Entity::setAllCollisionShapesAttribute(
          body, CollisionShapeAttribute::Solid, solid );
      auto& target = add( level, body );
      // Only the pushed body crosses this sensor. Both endpoints miss it.
      auto sensor = cube( { .28F, 0, 0 }, .02F );
      Entity::setAllCollisionShapesAttribute(
          sensor, CollisionShapeAttribute::Solid, false );
      auto& probe = add( level, sensor );
      level.update( dt );
      const auto& messages = target.record().m_messages;
      const auto& result = level.state( target.id() );
      check( messages.size() == ( solid ? 2U : 1U ) &&
                 messages.front().m_blocking == solid &&
                 near( messages.front().m_fraction, 1.F / 12.F ),
             "wrong contact time or duplicate bone strike" );
      const auto& crossing = probe.record().m_messages;
      check( solid ? crossing.size() == 1 &&
                         crossing.front().m_sourceId == target.id() &&
                         near( crossing.front().m_fraction, .20F / .36F )
                   : crossing.empty(),
             "incorrect sensor crossing during a bone push" );
      // The leading face ends at +23 cm. The target extends 10 cm each way.
      check( near( result.m_transform.m_position.x, solid ? .33F : 0.F ) &&
                 result.m_physics.m_velocity == glm::vec3{} &&
                 level.state( id ).m_transform.m_position == glm::vec3{},
             "bone strike crossed the target or moved a sensor" );
    }
  }

  auto boneRotation() -> void
  {
    using engine::game::AnimationPath;
    using engine::game::AssetId;
    using engine::game::Model;
    // The blade turns about its own centre. Both endpoint poses miss.
    Model::Data data;
    data.m_bones.resize( 1 );
    data.m_collisionMeshTemplate.push_back(
        { .m_name = "blade", .m_boneIndex = 0, .m_size = { 2.F, .1F, .1F } } );
    const auto s = std::sin( glm::radians( 22.5F ) );
    const auto c = std::cos( glm::radians( 22.5F ) );
    data.m_animations.push_back(
        { .m_name = "swing",
          .m_tracks = {
              { .m_boneIndex = 0,
                .m_path = AnimationPath::Rotation,
                .m_times = { 0.F, .02F },
                .m_values = { { 0, 0, -s, c }, { 0, 0, s, c } } } } } );
    const auto model =
        std::make_shared< const Model >( AssetId::None, std::move( data ) );
    Level level;
    auto body = cube( { .65F, 0, 0 }, .1F );
    body.m_physics = { .m_mass = 80.F, .m_gravityEnabled = false };
    auto& target = add( level, body );
    level.add( std::make_unique< ModelEntity >(
        model, TransformState{}, AnimationState{ .m_repeat = false } ) );
    level.update( dt );
    const auto& result = level.state( target.id() );
    const auto p = result.m_transform.m_position;
    const auto h = std::numbers::sqrt2_v< float > * .5F;
    check( target.record().m_messages.size() == 1 &&
               near( ( p.y - p.x ) * h, .05F + .1F * h ) && near( p.z, 0.F ) &&
               result.m_physics.m_velocity == glm::vec3{},
           "rotating bone swept through a stationary target" );
  }

  auto entityRotation() -> void
  {
    // Both endpoint poses miss the target. Only the entity turns.
    for ( const bool rotates : { true, false } )
    {
      Level level;
      auto blade = cube( {} );
      auto& shape = blade.m_geometry.m_collisionMesh.front();
      shape.m_dimensions = { 2.F, .1F, .1F };
      shape.m_rotateWithEntity = rotates;
      auto& weapon = add( level, blade );
      weapon.record().m_update = []( const Level&,
                                     UpdateState& newState ) -> void
      {
        newState.setRotation(
            glm::angleAxis( glm::radians( 90.F ), glm::vec3{ 0, 0, 1 } ) );
      };
      auto body = cube( { .46F, .46F, 0.F }, .1F );
      body.m_physics = { .m_mass = 80.F, .m_gravityEnabled = false };
      auto& target = add( level, body );
      level.update( dt );
      const auto& hits = target.record().m_messages;
      const auto p = level.state( target.id() ).m_transform.m_position;
      if ( !rotates )
      {
        check( hits.empty() && p == body.m_transform.m_position,
               "shape ignored rotation opt-out" );
        continue;
      }
      check( hits.size() == 1 && hits.front().m_blocking &&
                 hits.front().m_fraction > 0.F && hits.front().m_fraction < 1.F,
             "missed or duplicated rotating weapon contact" );
      // The leading face ends at x = -5 cm. The target is 10 cm wide.
      check( near( p.x, -.1F ) && p.y > body.m_transform.m_position.y &&
                 near( p.z, 0.F ),
             "rotating weapon passed through a solid target" );
    }
  }

  auto slidingAndScale() -> void
  {
    Level level;
    auto& actor = add( level, cube( { 0, 0, 0 } ) );
    auto wall = cube( { 2, 0, 0 } );
    wall.m_geometry.m_collisionMesh[ 0 ].m_dimensions.y = 20.F;
    add( level, wall );
    move( actor, { 4, 3, 0 } );
    level.update( dt );
    const auto& after = level.state( actor.id() );
    check( near( after.m_transform.m_position.x, 1.F ) &&
               near( after.m_transform.m_position.y, 3.F ) &&
               near( after.m_physics.m_velocity.x, 0.F ) &&
               near( after.m_physics.m_velocity.y, 150.F ),
           "wall slide" );
    move( actor, { -2, 0, 0 } );
    level.update( dt );
    check( actor.record().m_calls == 1, "departing surface triggered again" );
    actor.record().m_update = []( const Level&, UpdateState& newState ) -> void
    {
      newState.setScale( { 6.F, 1.F, 1.F } );
    };
    level.update( dt );
    check( actor.record().m_calls == 2, "scale-only contact" );
  }
}  // namespace

auto main() -> int
{
  try
  {
    snapshots();
    dirtyStateCopies();
    wakeOnTrigger();
    registrySelection();
    registryQueryPaths();
    registryAtHorizon();
    registryMovement();
    registryBounds();
    registryLighting();
    sceneSubmission();
    debugKeys();
    headOn( false );
    headOn( true );
    inputTimes();
    sameTickResponse();
    freeMotion();
    acceleratedImpact();
    turnDuringTick();
    relativeAcceleration();
    sustainedContact();
    changingSupport();
    rotatedOverlap();
    contactAfterCorrection( false );
    contactAfterCorrection( true );
    abortedTrigger();
    swappedShapes();
    coincidentShapes();
    tickBoundary();
    wallAndCrossing();
    contactRecipients();
    sensors();
    changingGeometry();
    modelLocalIds();
    tickAttributes();
    contextualTriggers();
    stationaryContacts();
    crossingOutsideStartCells();
    pushedIntoNewCell();
    projectedTargets();
    sightAndSignals();
    attachmentSweep();
    nonWalkableSide( true );
    nonWalkableSide( false );
    nonWalkableBodyOnGround();
    nonWalkablePose();
    animationOnly();
    boneTranslation();
    boneRotation();
    entityRotation();
    slidingAndScale();
    std::cout << "game_ext tick tests passed\n";
    return EXIT_SUCCESS;
  }
  catch ( const std::exception& e )
  {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
