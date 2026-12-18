#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

#include "engine/Camera3D.h"
#include "engine/CollisionHandler.h"
#include "engine/LevelRegistry.h"
#include "engine/Engine.h"
#include "engine/GameObject.h"
#include "engine/GameLevel.h"
#include "engine/Model3D.h"
#include "engine/platform/Platform.h"
#include "game/Game.h"
#include "game/Models.h"
#include "engine/SceneIndex.h"

namespace
{
struct Sample
{
  int total{};
  int active{};
  int visible{};
  int destroyed{};
  int decals{};
  int lamps{};
};

Sample scene;

auto check( bool ok, const char* message ) -> void
{
  if ( !ok )
  {
    std::cerr << message << '\n';
    std::exit( EXIT_FAILURE );
  }
}
}  // namespace

// The Node test drives the normal game update and render queue without WebGL.
namespace engine::Platform
{
auto initialize() -> bool
{
  return true;
}
auto run( Engine&, InputQueue& ) -> void
{
}
auto terminate() -> void
{
}
}  // namespace engine::Platform

extern "C" auto recordWorldState( int total, int active, int visible, int,
                                  float, float ) -> void
{
  scene.total = total;
  scene.active = active;
  scene.visible = visible;
}
extern "C" auto recordIsoState( float, float, int destroyed, int, float, int,
                                int, int, int ) -> void
{
  scene.destroyed = destroyed;
}
extern "C" auto recordEffectsState( int, int decals, int, int, int, int,
                                    int lamps, int ) -> void
{
  scene.decals = decals;
  scene.lamps = lamps;
}
extern "C" auto recordCollisionState( unsigned int, unsigned int, int ) -> void
{
}

auto testScrolling() -> void
{
  using engine::Key;
  engine::GameLevel roomLevel;
  engine::LevelRegistry roomRegistry;
  engine::SceneIndex index{ roomRegistry };
  engine::CollisionHandler roomCollisions{ roomLevel, roomRegistry };
  auto roomOwner = std::make_shared<engine::GameObject>();
  auto& room = *roomOwner;
  engine::GameObject chair;
  room.setId( 100 );
  chair.setId( 101 );
  chair.setPosition( { 40, 0, 0 } );
  chair.setPrimitive( { .material = 1U } );
  chair.setCollision( { { .halfExtent = { .5F, .5F, .5F } } } );
  room.attach( std::move( chair ) );
  room.setPosition( { -40, 0, 0 } );
  check( roomLevel.addGameObject( roomOwner ), "Register room owner" );
  const engine::CameraView origin{ {}, 1.F };
  index.sync( room, {}, { 1, 1, 1 }, engine::UpdateMode::Nearby );
  roomRegistry.set( room.id(), *index.find( room.id() ) );
  const auto initialColliders = roomCollisions.colliders( room.id(), engine::CollisionQuery::Movement );
  check( initialColliders.size() == 1 && initialColliders.front().id == 101 &&
             initialColliders.front().position == glm::vec3{ 0.F },
         "Child collider is registered at its composed world pose" );
  check( index.drawList( origin ).visible.size() == 1 &&
             index.updates( origin ).size() == 1,
         "Child bounds select their owner once" );
  room.setRotation( { 3.14159265F, 0, 0 } );
  index.sync( room, {}, { 1, 1, 1 }, engine::UpdateMode::Nearby );
  roomRegistry.set( room.id(), *index.find( room.id() ) );
  check( index.drawList( origin ).visible.empty() &&
             index.updates( origin ).empty(),
         "Moved group removes old registration" );
  const auto rotatedColliders = roomCollisions.colliders( room.id(), engine::CollisionQuery::Movement );
  check( rotatedColliders.size() == 1 && rotatedColliders.front().id == 101 &&
             std::abs( rotatedColliders.front().position.x + 80.F ) < .001F &&
             roomRegistry.candidates( { -1, -1, -1 }, { 1, 1, 1 } ).empty(),
         "Rotated owner updates child collision and removes old membership" );
  room.clearAttachments();
  index.sync( room, {}, { 1, 1, 1 }, engine::UpdateMode::Nearby );
  roomRegistry.set( room.id(), *index.find( room.id() ) );
  check( roomCollisions.colliders( room.id(), engine::CollisionQuery::Movement ).empty(),
         "Detached children leave the owner registration" );
  engine::Engine engine{ nullptr };
  {
    auto level = std::make_shared<engine::GameLevel>();
    auto body = std::make_shared<engine::GameObject>();
    body->setId( 900001U );
    body->setPosition( { 1, 0, 0 } );
    body->setCollision( { { .halfExtent = { .5F, .5F, .5F } } } );
    body->setFragmentLayout( std::make_shared<const engine::FragmentLayout>(
        engine::FragmentLayout{ { .collider = { .halfExtent = { .5F, .5F, .5F } } } } ) );
    body->setDamageQueryable( true );
    check( level->addGameObject( body ), "Register shared root" );
    check( engine.activateLevel( level ), "Activate level" );
    check( &level->object( body->id() ) == body.get(), "Level preserves object identity" );
    std::weak_ptr<engine::GameLevel> lifetime = level;
    level.reset();
    check( !lifetime.expired(), "Engine owns the active level" );
    const engine::CompoundCollider probe{
        .id = 900002U, .position = { 1, 0, 0 },
        .shapes = { { .halfExtent = { .1F, .1F, .1F } } } };
    check( !engine.damageSurfaces().overlap( probe ).empty(), "Initial collision projection" );
    body->setPosition( { 10, 0, 0 } );
    check( engine.damageSurfaces().overlap( probe ).empty(), "Old collision position removed" );
    auto moved = probe;
    moved.position = { 10, 0, 0 };
    check( !engine.damageSurfaces().overlap( moved ).empty(), "Direct mutation updates collision" );
    check( body->destroyFragment( 0 ), "Destroy shared object fragment" );
    check( engine.damageSurfaces().overlap( moved ).empty(), "Fragment removal updates collision" );
    engine.deactivateLevel();
    check( lifetime.expired(), "Deactivate releases level" );
    body->setPosition( { 20, 0, 0 } );
    check( body->position().x == 20.F, "External object survives level release" );
    auto next = std::make_shared<engine::GameLevel>();
    check( next->addGameObject( body ), "Detached object can enter another level" );
    check( engine.activateLevel( next ), "Reactivate shared root" );
    check( next->removeGameObject( *body ), "Remove active root" );
    body->setPosition( { 30, 0, 0 } );
    check( !engine.damageSurfaces().find( body->id() ), "Removed object is not indexed" );
    engine.deactivateLevel();
  }
  std::vector<engine::ModelRef> resources;
  for ( std::size_t id = 0; id < static_cast<std::size_t>( game::Model::Count );
        ++id )
    resources.push_back( std::make_shared<const engine::Model3D>(
        engine::Model3D{ .id = id, .name = {}, .meshes = {} } ) );
  game::Game game{ resources };
  game.initialize( engine );
  engine::EventQueue input;
  engine::RenderQueue queue;
  const auto advance = [ & ]( int count ) -> void
  {
    for ( int tick = 0; tick < count; ++tick )
    {
      input.swapQueues();
      game.update( .02, input );
    }
    queue.clear();
    queue.setAlpha( .5F );
    game.draw( queue );
  };
  advance( 5 );
  check( queue.models( game::Model::ImportedPlayer ).size() == 1 &&
             queue.models( game::Model::ImportedSaw ).size() == 1,
         "Static player and separate stowed saw must enter the render queue" );
  input.push( { Key::Space, true } );
  advance( 20 );
  check(
      queue.models( game::Model::ImportedPlayer ).size() == 1 &&
          queue.models( game::Model::ImportedSaw ).size() == 1,
      "Static player and separate deployed saw must enter the render queue" );
  input.push( { Key::Space, false } );
  // Let the emitter and every airborne droplet expire before counting marks.
  advance( 200 );
  const auto home = scene;
  // The starting west wall is hit at y=0. Check the real surviving geometry:
  // clear lower center, preserved upper band, neighboring intact wall.
  const auto wallAt = [ & ]( float y, float z ) -> bool
  {
    const auto walls = queue.boxes().find( 29U );
    if ( walls == queue.boxes().end() ) return false;
    return std::ranges::any_of(
        walls->second,
        [ y, z ]( const engine::Instance& box ) -> bool
        {
          return box.material == 29U &&
                 std::abs( box.position.x - 1.0F ) < .001F &&
                 std::abs( box.position.y - y ) < box.scale.y * .5F &&
                 std::abs( box.position.z - z ) < box.scale.z * .5F;
        } );
  };
  // Probe cell interiors, not the shared boundaries between adjacent cells.
  check( !wallAt( .06F, .65F ) && !wallAt( .49F, .65F ) &&
             !wallAt( -.49F, .65F ) && wallAt( .06F, 2.61F ) &&
             wallAt( 1.56F, .65F ),
         "Wall breach must be broad below a surviving lintel" );
  const auto stains = [ & ]()
  {
    return std::ranges::count_if( queue.quads(),
                                  []( const engine::Instance& item ) -> bool
                                  {
                                    return item.material >= 9 &&
                                           item.material <= 11;
                                  } );
  };
  const auto marks = stains();
  check( home.destroyed > 0 && home.decals > 0 && home.lamps == 6 && marks > 0,
         "Damage and stains required at origin" );
  input.push( { Key::Left, true } );
  input.push( { Key::Up, true } );
  advance( 300 );
  const auto west = scene;
  std::cout << "A10 total " << home.total << ", active/visible at origin "
            << home.active << "/" << home.visible << ", west " << west.active
            << "/" << west.visible << ", camera x " << queue.camera().target().x << '\n';
  check( std::abs( queue.camera().target().x + 49.92F ) < .01F,
         "Interpolated follow camera must pass the old boundary" );
  check( west.active < home.active && west.active > 0 &&
             west.visible < west.total / 2,
         "Update and draw sets must follow camera" );
  check( stains() == 0 && west.decals == home.decals,
         "Distant stains stay stored and leave the draw queue" );
  check( !queue.models( game::Model::Bed ).empty(),
         "Outpost furniture enters view" );
  check( queue.lightCount() >= 2, "Outpost lighting was lost" );
  input.push( { Key::Left, false } );
  input.push( { Key::Right, true } );
  advance( 50 );
  check( queue.camera().target().y > 7.8F, "Outpost doorway must be traversable" );
  advance( 55 );
  check( queue.camera().target().y > 13 && queue.camera().target().y < 14,
         "Outpost wall must block movement" );
  input.push( { Key::Up, false } );
  input.push( { Key::Right, false } );
  input.push( { Key::Left, true } );
  input.push( { Key::Down, true } );
  advance( 85 );
  input.push( { Key::Left, false } );
  input.push( { Key::Right, true } );
  advance( 300 );
  check( std::abs( queue.camera().target().x + 2.08F ) < .02F &&
             std::abs( queue.camera().target().y ) < .2F,
         "Return trip must reach the start" );
  std::cout << "Home/return marks " << marks << "/" << stains() << ", stored "
            << home.decals << "/" << scene.decals << ", lamps " << home.lamps
            << "/" << scene.lamps << ", damage " << home.destroyed << "/"
            << scene.destroyed << "\n";
  check( scene.destroyed == home.destroyed && scene.lamps == home.lamps &&
             stains() == marks,
         "Damage, lamps and marks must survive the round trip" );
  input.push( { Key::ReleaseAll, true } );
  input.push( { Key::R, true } );
  advance( 5 );
  check( scene.total == home.total && scene.decals == 0 &&
             scene.destroyed == 0 && scene.lamps == 7,
         "Reset must restore one clean world" );
  std::cout << "A10 round trip, collisions, persistence and reset passed\n";
}
