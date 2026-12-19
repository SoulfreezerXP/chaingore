#include "game/Game.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <memory>
#include <numbers>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/ObjectId.h"
#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/GameObject.h"
#include "engine/Camera3D.h"
#include "engine/Model3D.h"
#include "engine/Model3DLoader.h"
#include "engine/TextureStore.h"
#include "engine/RenderQueue.h"
#include "game/Models.h"
#include "game/SceneEffects.h"
#include "engine/GameLevel.h"

extern "C" auto recordWorldState( int total, int active, int visible,
                                  int shadows, float x, float y ) -> void;
extern "C" auto recordCollisionState( unsigned int contact, unsigned int tests,
                                      int visible ) -> void;
extern "C" auto recordEffectsState( int particles, int decals, int wallDecals,
                                    int emitters, int lights, int furniture,
                                    int lamps, int enemyLights ) -> void;
extern "C" auto recordIsoState( float x, float y, int destroyed, int particles,
                                float length, int attacks, int remaining,
                                int active, int blending ) -> void;

namespace game
{
namespace
{
constexpr float pi = std::numbers::pi_v<float>;

constexpr float wallHeight = 2.8F;
constexpr float wallThickness = .34F;
constexpr float wallCell = .25F;
constexpr float wallCourse = .40F;
constexpr float breachClearance = 2.40F;
constexpr float worldEdge = 80;
constexpr engine::ObjectId playerId = 1;
constexpr engine::ObjectId farmhouseId = 2;
constexpr engine::ObjectId campfireLightId = 7;
constexpr engine::ObjectId playerVisualId = 900000U;
constexpr engine::ObjectId playerLightId = 900002U;
constexpr engine::ObjectId sawLightId = 900003U;
constexpr glm::vec2 campfirePosition{ -4.4F, -3.2F };
constexpr glm::vec2 farmhouseCenter{ 7, 0 };
constexpr glm::vec3 chimneyOffset{ 3, 2, 6.20F };
constexpr std::array<glm::vec2, 4> outposts{
    { { -50, 8 }, { 50, 8 }, { -8, -50 }, { 8, 50 } } };
constexpr engine::ObjectId wallBase = 100;
constexpr engine::ObjectId enemyBase = 10000;
constexpr engine::ObjectId propBase = 20000;
constexpr float lampHeight = 1.35F;
constexpr std::array<glm::vec4, 4> enemyLightColors{
    { { .30F, .85F, .44F, 2.4F },
      { .34F, .56F, 1.0F, 2.5F },
      { .92F, .30F, .62F, 2.4F },
      { 1.0F, .56F, .25F, 2.3F } } };

auto direction( float angle ) -> glm::vec2
{
  return { std::cos( angle ), std::sin( angle ) };
}

auto roofVisible( glm::vec2 center, glm::vec2 camera ) -> bool
{
  return std::abs( camera.x - center.x ) >= 6.0F ||
         std::abs( camera.y - center.y ) >= 6.0F;
}

auto turn( float from, float to, float maxStep ) -> float
{
  return from + std::clamp( std::remainder( to - from, 2.0F * pi ), -maxStep,
                            maxStep );
}

auto shape( engine::RenderQueue& queue, engine::Mesh mesh, glm::vec3 position,
            glm::vec3 scale, glm::vec3 rotation, engine::MaterialID material,
            glm::vec4 color ) -> void
{
  queue.add( mesh, { .position = position, .scale = scale,
                     .rotation = rotation, .material = material, .color = color } );
}

auto box( engine::RenderQueue& queue, glm::vec3 position, glm::vec3 scale,
          glm::vec3 rotation, engine::MaterialID material, glm::vec4 color ) -> void
{
  shape( queue, engine::Mesh::Box, position, scale, rotation, material, color );
}

// Small decorative fire: logs, stones, a camera-facing flame shader and
// the existing smoke/light systems. Not a gameplay hazard.
auto drawCampfire( engine::RenderQueue& queue, glm::vec2 center, float time )
    -> void
{
  for ( int index = 0; index < 9; ++index )
  {
    const auto angle = static_cast<float>( index ) * ( 2.0F * pi / 9.0F );
    const auto offset = direction( angle ) * .48F;
    shape( queue, engine::Mesh::Sphere, { center + offset, .09F },
           { .31F, .23F, .18F }, { angle, 0, 0 }, 38U, { .61F, .59F, .54F, 0 } );
  }
  for ( int index = 0; index < 4; ++index )
  {
    const auto angle = static_cast<float>( index ) * pi * .25F;
    box( queue, { center, .13F + .025F * static_cast<float>( index ) },
         { .72F, .14F, .13F }, { angle, 0, 0 }, 8U, { .34F, .24F, .17F, 0 } );
  }
  // Camera-facing flame. Local Y follows the actual camera's vertical.
  const auto& camera = queue.camera();
  const glm::vec3 position{ center, .63F };
  const glm::mat4 pose{ glm::vec4{ camera.right() * .88F, 0 },
                       glm::vec4{ camera.vertical() * 1.19F, 0 },
                       glm::vec4{ -camera.forward(), 0 }, glm::vec4{ position, 1 } };
  queue.addTransparent( { .position = position, .scale = { .88F, 1.19F, 1 },
                          .material = 80U,
                          .color = { 1, 1, 1, std::fmod( time, 1024.0F ) },
                          .world = pose } );
}

// The same transparent artwork can be placed independently on any flat floor.
auto drawSurfaceDetails( engine::RenderQueue& queue ) -> void
{
  const engine::CameraView view{ queue.camera(), queue.aspectRatio() };
  struct SurfaceDetail
  {
    glm::vec2 position;
    glm::vec2 size;
    float angle;
    engine::MaterialID material;
  };
  constexpr engine::MaterialID leaves = 30U;
  constexpr engine::MaterialID gravel = 31U;
  constexpr engine::MaterialID dirt = 32U;
  constexpr engine::MaterialID scuffs = 33U;
  const std::array details{ SurfaceDetail{ .position = { -5.6F, -2.0F },
                                           .size = { 3.8F, 2.5F },
                                           .angle = .3F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { -3.4F, 3.8F },
                                           .size = { 3.0F, 2.0F },
                                           .angle = -.7F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { -8.8F, 3.6F },
                                           .size = { 4.0F, 3.0F },
                                           .angle = 1.1F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { -6.1F, 6.7F },
                                           .size = { 3.2F, 2.5F },
                                           .angle = -.3F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { -.4F, 7.7F },
                                           .size = { 3.3F, 2.3F },
                                           .angle = .6F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { 15.1F, 5.3F },
                                           .size = { 3.6F, 2.9F },
                                           .angle = 1.8F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { 8.4F, -8.7F },
                                           .size = { 3.2F, 2.1F },
                                           .angle = -.2F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { -9.0F, -8.5F },
                                           .size = { 3.1F, 2.1F },
                                           .angle = .8F,
                                           .material = leaves },
                            SurfaceDetail{ .position = { -.1F, -3.4F },
                                           .size = { 2.3F, 1.4F },
                                           .angle = .5F,
                                           .material = gravel },
                            SurfaceDetail{ .position = { -2.6F, -6.5F },
                                           .size = { 3.0F, 1.5F },
                                           .angle = -.2F,
                                           .material = gravel },
                            SurfaceDetail{ .position = { 6.1F, -7.0F },
                                           .size = { 2.8F, 1.3F },
                                           .angle = .1F,
                                           .material = gravel },
                            SurfaceDetail{ .position = { 11.7F, -7.6F },
                                           .size = { 3.1F, 1.6F },
                                           .angle = .8F,
                                           .material = gravel },
                            SurfaceDetail{ .position = { -10.0F, -3.2F },
                                           .size = { 2.6F, 1.5F },
                                           .angle = 1.7F,
                                           .material = gravel },
                            SurfaceDetail{ .position = { -1.0F, 2.6F },
                                           .size = { 4.6F, 2.8F },
                                           .angle = .7F,
                                           .material = dirt },
                            SurfaceDetail{ .position = { -5.8F, -5.3F },
                                           .size = { 4.0F, 2.9F },
                                           .angle = .4F,
                                           .material = dirt },
                            SurfaceDetail{ .position = { -.5F, -5.2F },
                                           .size = { 3.0F, 2.0F },
                                           .angle = -.1F,
                                           .material = dirt },
                            SurfaceDetail{ .position = { 7.0F, -5.4F },
                                           .size = { 1.8F, 1.1F },
                                           .angle = .4F,
                                           .material = dirt },
                            SurfaceDetail{ .position = { 7.2F, -3.8F },
                                           .size = { 2.1F, 1.4F },
                                           .angle = 1.3F,
                                           .material = scuffs },
                            SurfaceDetail{ .position = { 4.8F, -1.9F },
                                           .size = { 2.5F, 1.4F },
                                           .angle = .1F,
                                           .material = scuffs },
                            SurfaceDetail{ .position = { 10.5F, -1.1F },
                                           .size = { 2.1F, 1.2F },
                                           .angle = .2F,
                                           .material = scuffs },
                            SurfaceDetail{ .position = { 3.7F, 2.0F },
                                           .size = { 2.4F, 1.6F },
                                           .angle = .9F,
                                           .material = scuffs },
                            SurfaceDetail{ .position = { 9.7F, 4.2F },
                                           .size = { 2.0F, 1.2F },
                                           .angle = -.1F,
                                           .material = scuffs },
                            SurfaceDetail{ .position = { 5.4F, 5.0F },
                                           .size = { 2.7F, 1.5F },
                                           .angle = .8F,
                                           .material = dirt } };
  for ( const auto& detail : details )
  {
    if ( !view.overlaps( { detail.position, 0 },
                         glm::vec3{ glm::length( detail.size ) * .5F } ) )
      continue;
    shape( queue, engine::Mesh::Quad, { detail.position, .018F },
           { detail.size, 1.0F }, { detail.angle, 0.0F, 0.0F }, detail.material,
           { 1.0F, 1.0F, 1.0F, 0.0F } );
  }
}

auto animateLimbs( engine::GameObject& body, float time, float worldX ) -> void
{
  const auto sway = std::sin( time * 8.F + worldX ) * .18F;
  for ( std::size_t i = 0; i < 2; ++i )
  {
    const auto sign = i == 0 ? -1.F : 1.F;
    body.setChildPose( 2 + i, { sign * sway, sign * .18F, .38F },
                       { 0, sign * sway, 0 }, { .23F, .24F, .68F } );
  }
}
auto attachPrimitive( engine::GameObject& owner, engine::ObjectId id,
                      glm::vec3 position, glm::vec3 size, glm::vec3 rotation,
                      engine::MaterialID material, glm::vec4 tint,
                      engine::Mesh mesh = engine::Mesh::Box,
                      bool transparent = false ) -> void
{
  engine::GameObject part;
  part.setId( id );
  part.setPosition( position );
  part.setScale( size );
  part.setRotation( rotation );
  part.setTint( tint );
  part.setPrimitive( { .mesh = mesh, .material = material,
                       .transparent = transparent } );
  owner.attach( std::move( part ) );
}
auto attachLight( engine::GameObject& body, engine::ObjectId id,
                  glm::vec3 offset, float radius, glm::vec4 color ) -> void
{
  engine::GameObject light;
  light.setId( id );
  light.setPosition( offset );
  light.setLight( { .radius = radius, .colorStrength = color } );
  body.attach( std::move( light ) );
}
}  // namespace

auto Game::random() -> float
{
  m_seed ^= m_seed << 13U;
  m_seed ^= m_seed >> 17U;
  m_seed ^= m_seed << 5U;
  return static_cast<float>( m_seed >> 8U ) / 16777216.0F;
}

auto Game::addWall( glm::vec2 start, glm::vec2 end, float bottom, float height )
    -> void
{
  const auto delta = end - start;
  const auto count =
      static_cast<int>( std::ceil( glm::length( delta ) / wallCell ) );
  const auto step = delta / static_cast<float>( count );
  const bool alongX = std::abs( delta.x ) > std::abs( delta.y );
  const glm::vec3 scale{ alongX ? std::abs( step.x ) : wallThickness,
                         alongX ? wallThickness : std::abs( step.y ), height };
  engine::GameObject body;
  body.setId( wallBase + static_cast<engine::ObjectId>( m_damageRules.size() ) );
  body.setPosition( { ( start + end ) * .5F, bottom + height * .5F } );
  const auto bounds = scale + glm::vec3{ std::abs( delta.x - step.x ),
                                        std::abs( delta.y - step.y ), 0 };
  body.setPrimitive( { .material = 29U, .size = bounds } );
  body.setCollision( { { .halfExtent = bounds * .5F } } );
  engine::FragmentLayout layout;
  const auto top = bottom + height;
  const auto firstCourse =
      static_cast<int>( std::floor( bottom / wallCourse ) );
  const auto lastCourse = static_cast<int>( std::ceil( top / wallCourse ) );
  layout.reserve(
      static_cast<std::size_t>( count ) *
      static_cast<std::size_t>( lastCourse - firstCourse ) );
  for ( int i = 0; i < count; ++i )
  {
    const auto xy = start + step * ( static_cast<float>( i ) + .5F );
    for ( int course = firstCourse; course < lastCourse; ++course )
    {
      const auto low =
          std::max( bottom, static_cast<float>( course ) * wallCourse );
      const auto high =
          std::min( top, static_cast<float>( course + 1 ) * wallCourse );
      if ( high - low < .001F ) continue;
      const glm::vec3 center{ xy, ( low + high ) * .5F };
      const glm::vec3 half{ scale.x * .5F, scale.y * .5F,
                            ( high - low ) * .5F };
      const auto offset = center - body.position();
      layout.push_back(
          { .collider = { .offset = offset, .halfExtent = half },
            .primitive = engine::PrimitiveVisual{
                .material = 29U, .offset = offset, .size = half * 2.F },
            .debrisMaterial = 29U } );
    }
  }
  body.setFragmentLayout(
      std::make_shared<const engine::FragmentLayout>( std::move( layout ) ) );
  addDamageObject( std::move( body ), { .kind = DamageKind::Wall }, {},
                   bounds * .5F + glm::vec3{ .05F } );
}

auto Game::addWindow() -> void
{
  // Real wall opening and a separately destructible, transparent pane.
  addWall( { 1, -6 }, { 1, 2.5F } );
  addWall( { 1, 4 }, { 1, 6 } );
  addWall( { 1, 2.5F }, { 1, 4 }, 0.0F, 1.0F );
  addWall( { 1, 2.5F }, { 1, 4 }, 2.1F, .7F );
  addPane( { 1, 3.25F, 1.55F }, { .045F, 1.5F, 1.1F } );
}

auto Game::addPane( glm::vec3 position, glm::vec3 size ) -> void
{
  engine::GameObject body;
  body.setId( wallBase + static_cast<engine::ObjectId>( m_damageRules.size() ) );
  body.setPosition( position );
  body.setCollision( { { .halfExtent = size * .5F } } );
  body.setFragmentLayout( std::make_shared<const engine::FragmentLayout>(
      engine::FragmentLayout{ { .collider = { .halfExtent = size * .5F },
                                .debrisMaterial = 3U } } ) );
  const bool alongX = size.x > size.y;
  const auto width = alongX ? size.x : size.y;
  const auto yaw = alongX ? pi * .5F : 0.F;
  const glm::vec3 tangent = alongX ? glm::vec3{ 1, 0, 0 }
                                   : glm::vec3{ 0, 1, 0 };
  const glm::vec3 frame = alongX ? glm::vec3{ .075F, .24F, 1.20F }
                                : glm::vec3{ .24F, .075F, 1.20F };
  const glm::vec3 rail = alongX ? glm::vec3{ width + .12F, .24F, .08F }
                               : glm::vec3{ .24F, width + .12F, .08F };
  const glm::vec4 timber{ .50F, .41F, .31F, 0 };
  auto next = 6000000U + body.id() * 10U;
  for ( const float offset : { -.5F, 0.F, .5F } )
  {
    attachPrimitive( body, next++, tangent * ( width * offset ), frame, {},
                     14U, timber );
    attachPrimitive( body, next++, { 0, 0, size.z * offset }, rail, {},
                     14U, timber );
  }
  attachPrimitive( body, next, {}, { size.z, width, 1 }, { yaw, pi * .5F, 0 },
                   36U, alongX ? glm::vec4{ .85F, .51F, .19F, .46F }
                               : glm::vec4{ .32F, .58F, .64F, .30F },
                   engine::Mesh::Quad, true );
  addDamageObject( std::move( body ), { .kind = DamageKind::Glass }, {},
                   size * .5F + glm::vec3{ .05F } );
}

auto Game::addLamp( engine::ObjectId id, glm::vec2 position ) -> void
{
  const glm::vec3 size{ .44F, .44F, lampHeight };
  engine::GameObject body;
  body.setId( id );
  body.setPosition( { position, lampHeight * .5F } );
  body.setCollision( { { .halfExtent = size * .5F } } );
  body.setFragmentLayout( std::make_shared<const engine::FragmentLayout>(
      engine::FragmentLayout{ { .collider = { .halfExtent = size * .5F },
                                .debrisMaterial = 4U } } ) );
  auto next = 6000000U + id * 10U;
  attachPrimitive( body, next++, { 0, 0, .07F - lampHeight * .5F },
                   { .39F, .38F, .14F }, {}, 4U, { .33F, .24F, .13F, 0 } );
  attachPrimitive( body, next++, { 0, 0, .61F - lampHeight * .5F },
                   { .08F, .08F, 1.10F }, {}, 4U, { .45F, .32F, .16F, 0 } );
  attachPrimitive( body, next, { 0, 0, 1.19F - lampHeight * .5F },
                   { .46F, .44F, .32F }, {}, 4U, { 1.0F, .68F, .32F, .85F },
                   engine::Mesh::Sphere );
  attachLight( body, 1000000U + id, { 0, 0, 1.30F - lampHeight * .5F },
               7.0F, { 1.0F, .66F, .30F, 4.0F } );
  addDamageObject( std::move( body ), { .kind = DamageKind::Lamp }, {},
                   size * .5F + glm::vec3{ .05F } );
  ++m_lamps;
}

auto Game::player() -> engine::GameObject&
{
  return m_level->object( playerId );
}

auto Game::player() const -> const engine::GameObject&
{
  return m_level->object( playerId );
}

auto Game::addDamageObject( engine::GameObject body, DamageRules rules,
                            glm::vec3 visualCenter, glm::vec3 visualExtent ) -> void
{
  const auto id = body.id();
  m_damageRules.emplace( id, rules );
  body.setDamageQueryable( rules.kind == DamageKind::Wall );
  body.setVisualBounds( { .center = visualCenter, .extent = visualExtent } );
  if ( !m_level->addGameObject( std::make_shared<engine::GameObject>( std::move( body ) ) ) )
    std::cerr << "Duplicate damage object " << id << '\n';
}

auto Game::createObject( engine::ObjectId id ) -> engine::GameObject&
{
  auto object = std::make_shared<engine::GameObject>();
  object->setId( id );
  if ( !m_level->addGameObject( object ) )
    return m_level->object( id );
  return *object;
}

auto Game::reset() -> void
{
  m_level = std::make_shared<engine::GameLevel>();
  m_level->setAmbientLight( { .20F, .23F, .29F } );
  if ( !m_engine->activateLevel( m_level ) )
  {
    std::cerr << "Cannot activate game level\n";
    return;
  }
  m_active.clear();

  m_lamps = 0;
  m_enemyLights = 0;
  m_reportTicks = 0;
  m_damageRules.clear();
  m_effects.clear();
  m_bleeding.clear();
  m_bleeding.reserve( 55 );
  m_sawEmitter = ParticleEmitter{ ParticleType::Spark, 55.0F };
  m_chimneyEmitter = ParticleEmitter{ ParticleType::Smoke, 14.0F };
  m_chimneyEmitter.setOwner( farmhouseId );
  m_campfireSmoke = ParticleEmitter{ ParticleType::Smoke, 5.0F };
  m_selectedLights = 0;
  m_furnitureDestroyed = 0;
  addLight( 5, { -8.5F, 3.0F, 2.1F }, 6.0F, { .48F, .63F, .85F, 1.3F } );
  addLight( 6, { 9.75F, -6.25F, 1.6F }, 5.0F, { 1.0F, .54F, .18F, 3.2F } );
  addLight( campfireLightId, { campfirePosition, .8F }, 5.F, { 1, .46F, .13F, 4.15F } );
  auto& playerBody = createObject( playerId );
  playerBody.setSceneVisible( false );
  playerBody.setPosition( { -2, 0, 0 } );
  playerBody.setCollision( { { .offset = { 0, 0, .8F },
                               .halfExtent = { .24F, .24F, .76F } } } );
  engine::GameObject visual;
  visual.setId( playerVisualId );
  engine::GameObject tool;
  tool.setId( 900001U );
  tool.setModel( m_models[ Model::ImportedSaw ] );
  tool.setPosition( { -.5F, 0, .70F } );
  tool.setRotation( { 0, -pi * .5F, 0 } );
  tool.setScale( glm::vec3{ 1.17F } );
  visual.attach( std::move( tool ) );
  attachLight( visual, playerLightId, { 0, 0, 2 }, 8.F, { 1, .87F, .71F, 2 } );
  attachLight( visual, sawLightId, { 3.2F, 0, 1.4F }, 5.5F, { 1, .36F, .06F, 0 } );
  engine::GameObject character;
  character.setModel( m_models[ Model::ImportedPlayer ] );
  character.setRotation( { pi * .5F, 0, 0 } );
  character.advanceAnimation( "Idle_Loop", 0.F );
  visual.attach( std::move( character ) );
  playerBody.attach( std::move( visual ) );
  playerBody.snapshot();
  m_targetFacing = 0;
  m_sawAngle = 0.0F;
  m_previousSawAngle = m_sawAngle;
  m_sawHeight = .63F;
  m_deploy = 0;
  m_attacks = 0;
  m_time = 0;
  m_walk = 0;
  m_sawLength = 2.2F;
  m_destroyed = 0;
  m_seed = 725719U;
  m_cutting = false;
  m_enemies.clear();
  // Contiguous wall spans over a hidden local collision grid.
  addWindow();
  addWall( { 13, -6 }, { 13, 6 } );
  addWall( { 1, -6 }, { 6, -6 } );
  addWall( { 8, -6 }, { 9.0F, -6 } );
  addWall( { 10.5F, -6 }, { 13, -6 } );
  addWall( { 9.0F, -6 }, { 10.5F, -6 }, 0.0F, 1.0F );
  addWall( { 9.0F, -6 }, { 10.5F, -6 }, 2.1F, .7F );
  addPane( { 9.75F, -6, 1.55F }, { 1.5F, .045F, 1.1F } );
  addWall( { 1, 6 }, { 13, 6 } );
  addWall( { 1, 0 }, { 5, 0 } );
  addWall( { 7, 0 }, { 13, 0 } );
  addWall( { 7, 0 }, { 7, 2 } );
  addWall( { 7, 4 }, { 7, 6 } );
  const auto spawn = [ this ]( glm::vec2 position, EnemyState enemy ) -> void
  {
    const auto id = enemyBase + static_cast<engine::ObjectId>( m_enemies.size() );
    auto& body = createObject( id );
    body.setSceneVisible( false );
    body.setCollisionEnabled( false );
    body.setPosition( { position, 0 } );
    body.setCollision( { { .offset = { 0, 0, .76F },
                           .halfExtent = { .22F, .22F, .72F } } } );
    m_enemies.push_back( enemy );
  };
  spawn( { -.8F, .12F }, EnemyState{} );
  for ( const auto& pos :
        { glm::vec2{ 3, -3 }, glm::vec2{ 10, -3 }, glm::vec2{ 4, 3 },
          glm::vec2{ 10, 3 }, glm::vec2{ 11, 4 } } )
  {
    spawn( pos, { .patrol = { .9F, 0 },
                  .phase = random() * 2.0F * pi } );
  }
  for ( int i = 0; i < 49; ++i )
  {
    const auto col = static_cast<float>( i % 7 );
    const int rowIndex = i / 7;
    const auto row = static_cast<float>( rowIndex );
    glm::vec2 pos{ -15.5F + col * 4.4F, i < 21
                                            ? 8.0F + row * 1.65F
                                            : -8.0F - ( row - 3.0F ) * 2.1F };
    if ( i >= 33 )
    {
      const auto site = static_cast<std::size_t>( ( i - 33 ) / 4 );
      pos = outposts.at( site ) +
            glm::vec2{ -4.5F + 3.0F * static_cast<float>( ( i - 33 ) % 4 ),
                       -8.5F };
      if ( site == 0 ) pos.y = -4.5F;
    }
    spawn( pos,
           { .patrol = i % 2 == 0 ? glm::vec2{ 1.4F, 0 } : glm::vec2{ 0, 1.4F },
             .phase = static_cast<float>( i ) * .83F } );
  }
  m_remaining = static_cast<int>( m_enemies.size() );
  registerColliders();
}

// Game asset loading. GPU resources are still created by the renderer on demand.
auto Game::loadSurfaces() -> bool
{
  constexpr std::array names{ "neutral",
                              "wall",
                              "floor",
                              "metal",
                              "cloth",
                              "grass",
                              "path",
                              "roof-large-front",
                              "bark",
                              "spark",
                              "smoke",
                              "flame",
                              "spray",
                              "housing",
                              "wood",
                              "foliage",
                              "roof-large-back",
                              "skin",
                              "couch-back",
                              "couch-seat",
                              "couch-arm-side",
                              "bed-top",
                              "cabinet-front",
                              "couch-front",
                              "couch-arm-top",
                              "soil",
                              "plaster",
                              "ground-mask",
                              "wall-mask",
                              "surface-decals",
                              "masonry",
                              "roof-wood" };
  for ( const auto* name : names )
  {
    const auto prefix = std::string{ "/assets/shared_textures/" } + name;
    engine::Material material;
    material.alphaMode = engine::AlphaMode::Mask;
    material.alphaCutoff = .035F;
    material.layers.front().colorTexture = m_textures.loadPNG( prefix + "-color.png" );
    const auto normal = prefix + "-normal.png";
    material.layers.front().normalTexture = m_textures.find( normal );
    if ( !material.layers.front().normalTexture )
      material.layers.front().normalTexture =
          m_textures.find( "/assets/shared_textures/flat-normal.png" );
    if ( !material.layers.front().colorTexture || !material.layers.front().normalTexture )
    {
      std::cerr << "Cannot load surface material " << name << '\n';
      return false;
    }
    m_surfaces.push_back( std::move( material ) );
  }
  using engine::TextureProjection;
  using engine::RenderTechnique;
  const auto sources = m_surfaces;
  m_surfaces.resize( 81 );
  for ( std::size_t i = 0; i < sources.size(); ++i )
    m_surfaces.at( 40 + i ) = sources.at( i );
  auto& ground = m_surfaces.at( 5 );
  ground.layers.front().textureMapping.projection = TextureProjection::Ground;
  ground.layers.front().textureMapping.frequency = .25F;
  ground.renderTechnique = RenderTechnique::Terrain;
  ground.layers.push_back( sources.at( 25 ).layers.front() );
  auto& soil = ground.layers.at( 1 );
  soil.textureMapping = ground.layers.front().textureMapping;
  soil.blendMaskTexture = sources.at( 27 ).layers.front().colorTexture;
  soil.blendMaskMapping.projection = TextureProjection::Ground;
  soil.blendMaskMapping.uvTransform = { .5F, .5F, .02F, .02F };
  soil.blendMaskMapping.clampU = true;
  soil.blendMaskMapping.clampV = true;
  ground.terrainBlendFade = { 17.F, 25.F };
  soil.normalScale = .55F;
  ground.layers.front().normalScale = .55F;
  ground.keyLightSpecularStrength = .008F;
  ground.pointLightSpecularStrength = .012F;
  m_surfaces.at( 6 ).layers.front().textureMapping.projection = TextureProjection::Ground;
  m_surfaces.at( 6 ).layers.front().textureMapping.frequency = .65F;
  m_surfaces.at( 29 ) = sources.at( 1 );
  auto& wall = m_surfaces.at( 29 );
  wall.renderTechnique = RenderTechnique::VerticalBlend;
  wall.layers.push_back( sources.at( 26 ).layers.front() );
  auto& plaster = wall.layers.at( 1 );
  plaster.blendMaskTexture = sources.at( 28 ).layers.front().colorTexture;
  plaster.blendMaskMapping.projection = TextureProjection::World;
  plaster.blendMaskMapping.uvTransform = { 0.F, 0.F, 1.F / 7.F, 1.F / 2.8F };
  plaster.blendMaskMapping.clampV = true;
  plaster.normalScale = .7F;
  m_surfaces.at( 38 ) = sources.at( 30 );
  m_surfaces.at( 39 ) = sources.at( 31 );
  for ( auto id : { 1U, 29U, 38U } )
  {
    auto& mat = m_surfaces.at( id );
    mat.layers.front().textureMapping.projection = TextureProjection::World;
    mat.layers.front().textureMapping.frequency = .75F;
    mat.layers.front().normalScale = 1.15F;
  }
  plaster.textureMapping = wall.layers.front().textureMapping;
  for ( auto id : { 2U, 8U, 14U } )
  {
    auto& mat = m_surfaces.at( id );
    mat.layers.front().textureMapping.projection = TextureProjection::Scaled;
    mat.layers.front().textureMapping.frequency = .70F;
  }
  for ( auto id : { 7U, 16U, 39U } )
  {
    auto& mat = m_surfaces.at( id );
    mat.sideMaterialId = 14U;
    mat.layers.front().normalScale = 1.35F;
    mat.layers.front().textureMapping.uvTransform = { .5F / 512, .5F / 512, 511.F / 512, 267.F / 512 };
  }
  for ( auto id : { 9U, 10U, 11U, 12U } )
    m_surfaces.at( id ).renderTechnique = RenderTechnique::Stain;
  for ( auto id : { 3U, 13U } ) m_surfaces.at( id ).keyLightSpecularStrength = .32F;
  for ( std::size_t i = 0; i < 4; i++ )
  {
    auto& mat = m_surfaces.at( 30 + i );
    mat = sources.at( 29 );
    mat.layers.front().textureMapping.uvTransform = { ( 8.5F + 256 * static_cast<float>( i % 2 ) ) / 512,
               ( 8.5F + 256 * ( i < 2U ? 0.F : 1.F ) ) / 512, 239.F / 512,
               239.F / 512 };
  }
  m_surfaces.at( 35 ).renderTechnique = RenderTechnique::Smoke;
  m_surfaces.at( 36 ).renderTechnique = RenderTechnique::Glass;
  m_surfaces.at( 37 ) = sources.at( 17 );
  m_surfaces.at( 37 ).keyLightSpecularStrength = .17F;
  m_surfaces.at( 80 ).renderTechnique = RenderTechnique::Flame;
  return true;
}
auto Game::loadAssets() -> bool
{
  if ( !m_textures.loadShared( "/assets/shared_textures" ) || !loadSurfaces() )
  {
    std::cerr << "Cannot load shared game textures and surfaces\n";
    return false;
  }
  struct Package
  {
    Model key;
    const char* directory;
  };
  constexpr std::array packages{
      Package{ .key = Model::Tree, .directory = "tree" },
      Package{ .key = Model::Stool, .directory = "stool" },
      Package{ .key = Model::Couch, .directory = "couch" },
      Package{ .key = Model::Bed, .directory = "bed" },
      Package{ .key = Model::Cabinet, .directory = "cabinet" },
      Package{ .key = Model::Table, .directory = "table" },
      Package{ .key = Model::Shrub, .directory = "shrub" },
      Package{ .key = Model::Grass, .directory = "grass" },
      Package{ .key = Model::ActorTorso, .directory = "actor-torso" },
      Package{ .key = Model::ActorHead, .directory = "actor-head" },
      Package{ .key = Model::ActorLeg, .directory = "actor-leg" },
      Package{ .key = Model::ActorBoot, .directory = "actor-boot" },
      Package{ .key = Model::ActorArm, .directory = "actor-arm" },
      Package{ .key = Model::ActorForearm, .directory = "actor-forearm" },
      Package{ .key = Model::ActorHand, .directory = "actor-hand" },
      Package{ .key = Model::EnemyHead, .directory = "enemy-head" },
      Package{ .key = Model::SawHousing, .directory = "saw-housing" },
      Package{ .key = Model::SawBlade, .directory = "saw-blade" },
      Package{ .key = Model::SawTip, .directory = "saw-tip" },
      Package{ .key = Model::SawTooth, .directory = "saw-tooth" },
      Package{ .key = Model::TableFragmentTop,
               .directory = "table-fragment-top" },
      Package{ .key = Model::TableFragmentLeg0,
               .directory = "table-fragment-leg0" },
      Package{ .key = Model::TableFragmentLeg1,
               .directory = "table-fragment-leg1" },
      Package{ .key = Model::TableFragmentLeg2,
               .directory = "table-fragment-leg2" },
      Package{ .key = Model::TableFragmentLeg3,
               .directory = "table-fragment-leg3" },
      Package{ .key = Model::CouchFragment0_0,
               .directory = "couch-fragment-0-0" },
      Package{ .key = Model::CouchFragment0_1,
               .directory = "couch-fragment-0-1" },
      Package{ .key = Model::CouchFragment0_2,
               .directory = "couch-fragment-0-2" },
      Package{ .key = Model::CouchFragment0_3,
               .directory = "couch-fragment-0-3" },
      Package{ .key = Model::CouchFragment1_0,
               .directory = "couch-fragment-1-0" },
      Package{ .key = Model::CouchFragment2_0,
               .directory = "couch-fragment-2-0" },
      Package{ .key = Model::CouchFragment2_1,
               .directory = "couch-fragment-2-1" },
      Package{ .key = Model::CouchFragment3_0,
               .directory = "couch-fragment-3-0" },
      Package{ .key = Model::CouchFragment3_1,
               .directory = "couch-fragment-3-1" },
      Package{ .key = Model::CouchFragment4_0,
               .directory = "couch-fragment-4-0" },
      Package{ .key = Model::CouchFragment4_1,
               .directory = "couch-fragment-4-1" },
      Package{ .key = Model::BedFragment0_0, .directory = "bed-fragment-0-0" },
      Package{ .key = Model::BedFragment0_1, .directory = "bed-fragment-0-1" },
      Package{ .key = Model::BedFragment0_2, .directory = "bed-fragment-0-2" },
      Package{ .key = Model::BedFragment0_3, .directory = "bed-fragment-0-3" },
      Package{ .key = Model::BedFragment0_4, .directory = "bed-fragment-0-4" },
      Package{ .key = Model::BedFragment0_5, .directory = "bed-fragment-0-5" },
      Package{ .key = Model::BedFragment0_6, .directory = "bed-fragment-0-6" },
      Package{ .key = Model::BedFragment1_0, .directory = "bed-fragment-1-0" },
      Package{ .key = Model::BedFragment2_0, .directory = "bed-fragment-2-0" },
      Package{ .key = Model::BedFragment2_1, .directory = "bed-fragment-2-1" },
      Package{ .key = Model::CabinetFragment0_0,
               .directory = "cabinet-fragment-0-0" },
      Package{ .key = Model::CabinetFragment0_1,
               .directory = "cabinet-fragment-0-1" },
      Package{ .key = Model::CabinetFragment0_2,
               .directory = "cabinet-fragment-0-2" },
      Package{ .key = Model::CabinetFragment0_3,
               .directory = "cabinet-fragment-0-3" },
      Package{ .key = Model::CabinetFragment1_0,
               .directory = "cabinet-fragment-1-0" },
      Package{ .key = Model::CabinetFragment1_1,
               .directory = "cabinet-fragment-1-1" },
      Package{ .key = Model::CabinetFragment2_0,
               .directory = "cabinet-fragment-2-0" },
      Package{ .key = Model::CabinetFragment2_1,
               .directory = "cabinet-fragment-2-1" },
      Package{ .key = Model::StoolFragment0_0,
               .directory = "stool-fragment-0-0" },
      Package{ .key = Model::StoolFragment0_1,
               .directory = "stool-fragment-0-1" },
      Package{ .key = Model::StoolFragment0_2,
               .directory = "stool-fragment-0-2" },
      Package{ .key = Model::StoolFragment0_3,
               .directory = "stool-fragment-0-3" },
      Package{ .key = Model::StoolFragment0_4,
               .directory = "stool-fragment-0-4" },
      Package{ .key = Model::StoolFragment0_5,
               .directory = "stool-fragment-0-5" },
      Package{ .key = Model::StoolFragment0_6,
               .directory = "stool-fragment-0-6" },
      Package{ .key = Model::ImportedPlayer, .directory = "chaingore-player" },
      Package{ .key = Model::ImportedSaw, .directory = "imported-saw" } };
  static_assert( packages.size() == static_cast<std::size_t>( Model::Count ) );
  engine::Model3DLoader loader{ m_textures };
  m_models.resize( packages.size() );
  for ( const auto& package : packages )
  {
    const auto id = static_cast<std::size_t>( package.key );
    if ( m_models.at( id ) ) return false;
    auto model =
        loader.load( std::string{ "/assets/models/" } + package.directory, id );
    if ( !model )
    {
      std::cerr << "Cannot load model package " << package.directory << '\n';
      return false;
    }
    m_models.at( id ) = std::move( model );
  }
  return true;
}

// Prototype object definitions. Keep authored geometry and gameplay rules unchanged.
auto Game::addFurniture( engine::ObjectId id, glm::vec2 pos, Model model,
                         float yaw ) -> void
{
  engine::GameObject body;
  DamageRules rules;
  body.setId( id );
  body.setPosition( { pos, 0 } );
  if ( model == Model::Cabinet ) rules.dependentStart = 0;
  if ( model == Model::Bed ) rules.dependentStart = 7;
  body.setRotation( { yaw, 0, 0 } );
  body.setModel( m_models[ static_cast<std::size_t>( model ) ] );
  body.setTint( { .87F, .81F, .71F, 0 } );
  glm::vec3 bounds{};
  engine::FragmentLayout layout;
  const bool needsLayout = !m_furnitureLayouts.contains( model );
  if ( needsLayout ) layout.reserve( 12 );
  const auto add = [ & ]( Model fragment, glm::vec3 center, glm::vec3 half,
                          engine::MaterialID material ) -> void
  {
    if ( needsLayout )
      layout.push_back(
          { .collider = { .offset = center, .halfExtent = half },
            .model = m_models[ static_cast<std::size_t>( fragment ) ],
            .debrisMaterial = material } );
  };
  if ( model == Model::Table )
  {
    bounds = { 1.04F, .74F, .785F };
    add( Model::TableFragmentTop, { 0, 0, .605F }, { .52F, .37F, .18F }, 14 );
    add( Model::TableFragmentLeg0, { -.39F, .26F, .30F }, { .05F, .05F, .30F },
         14 );
    add( Model::TableFragmentLeg1, { -.39F, -.26F, .30F }, { .05F, .05F, .30F },
         14 );
    add( Model::TableFragmentLeg2, { .39F, .26F, .30F }, { .05F, .05F, .30F },
         14 );
    add( Model::TableFragmentLeg3, { .39F, -.26F, .30F }, { .05F, .05F, .30F },
         14 );
  }
  else if ( model == Model::Bed )
  {
    bounds = { 2.4F, 1.33F, 1.385F };
    body.setTint( { .87F, .83F, .75F, 0 } );
    add( Model::BedFragment0_0, { 0.0F, 0.0F, 0.24F }, { 1.2F, 0.625F, 0.16F },
         14 );
    add( Model::BedFragment0_1, { -1.03F, 0.5F, 0.1F },
         { 0.065F, 0.065F, 0.1F }, 14 );
    add( Model::BedFragment0_2, { -1.03F, -0.5F, 0.1F },
         { 0.065F, 0.065F, 0.1F }, 14 );
    add( Model::BedFragment0_3, { 1.03F, 0.5F, 0.1F }, { 0.065F, 0.065F, 0.1F },
         14 );
    add( Model::BedFragment0_4, { 1.03F, -0.5F, 0.1F },
         { 0.065F, 0.065F, 0.1F }, 14 );
    add( Model::BedFragment0_5, { -1.1F, 0.0F, 0.76F },
         { 0.085F, 0.665F, 0.625F }, 14 );
    add( Model::BedFragment0_6, { 1.12F, 0.0F, 0.4F }, { 0.065F, 0.63F, 0.34F },
         14 );
    add( Model::BedFragment1_0, { 0.0F, 0.0F, 0.53F }, { 1.09F, 0.58F, 0.16F },
         21 );
    add( Model::BedFragment2_0, { -0.67F, 0.28F, 0.76F },
         { 0.24F, 0.25F, 0.07F }, 4 );
    add( Model::BedFragment2_1, { -0.67F, -0.28F, 0.76F },
         { 0.24F, 0.25F, 0.07F }, 4 );
  }
  else if ( model == Model::Cabinet )
  {
    bounds = { 0.99F, 0.884F, 2.015F };
    body.setTint( { .85F, .78F, .66F, 0 } );
    add( Model::CabinetFragment0_0, { 0.0F, 0.0F, 1.0F },
         { 0.475F, 0.36F, 0.965F }, 14 );
    add( Model::CabinetFragment0_1, { 0.0F, 0.0F, 1.97F },
         { 0.495F, 0.375F, 0.045F }, 14 );
    add( Model::CabinetFragment0_2, { 0.0F, 0.0F, 0.08F },
         { 0.49F, 0.375F, 0.065F }, 14 );
    add( Model::CabinetFragment0_3, { 0.0F, -0.38F, 0.24F },
         { 0.43F, 0.025F, 0.12F }, 14 );
    add( Model::CabinetFragment1_0, { -0.23F, -0.37F, 1.12F },
         { 0.215F, 0.028F, 0.785F }, 22 );
    add( Model::CabinetFragment1_1, { 0.23F, -0.37F, 1.12F },
         { 0.215F, 0.028F, 0.785F }, 22 );
    add( Model::CabinetFragment2_0, { -0.041F, -0.42F, 1.03F },
         { 0.017F, 0.022F, 0.09F }, 3 );
    add( Model::CabinetFragment2_1, { 0.041F, -0.42F, 1.03F },
         { 0.017F, 0.022F, 0.09F }, 3 );
  }
  else if ( model == Model::Stool )
  {
    bounds = { 0.8F, 0.7F, 0.7F };
    body.setTint( { .73F, .59F, .43F, 0 } );
    add( Model::StoolFragment0_0, { 0.0F, 0.0F, 0.64F }, { 0.4F, 0.35F, 0.06F },
         14 );
    add( Model::StoolFragment0_1, { -0.29F, 0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_2, { -0.29F, -0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_3, { 0.29F, 0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_4, { 0.29F, -0.24F, 0.28F },
         { 0.05F, 0.05F, 0.28F }, 14 );
    add( Model::StoolFragment0_5, { 0.0F, 0.24F, 0.21F },
         { 0.29F, 0.033F, 0.033F }, 14 );
    add( Model::StoolFragment0_6, { 0.0F, -0.24F, 0.21F },
         { 0.29F, 0.033F, 0.033F }, 14 );
  }
  else
  {
    bounds = { 2.22F, 1.0F, 1.24F };
    add( Model::CouchFragment0_0, { -.90F, .32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment0_1, { -.90F, -.32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment0_2, { .90F, .32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment0_3, { .90F, -.32F, .09F }, { .07F, .07F, .09F },
         14 );
    add( Model::CouchFragment1_0, { 0, 0, .28F }, { 1.1F, .48F, .20F }, 23 );
    add( Model::CouchFragment2_0, { -.53F, -.04F, .54F }, { .49F, .38F, .125F },
         19 );
    add( Model::CouchFragment2_1, { .53F, -.04F, .54F }, { .49F, .38F, .125F },
         19 );
    add( Model::CouchFragment3_0, { -.53F, .36F, .88F }, { .51F, .14F, .36F },
         18 );
    add( Model::CouchFragment3_1, { .53F, .36F, .88F }, { .51F, .14F, .36F },
         18 );
    add( Model::CouchFragment4_0, { -.99F, 0, .67F }, { .12F, .48F, .27F },
         20 );
    add( Model::CouchFragment4_1, { .99F, 0, .67F }, { .12F, .48F, .27F }, 20 );
  }
  if ( needsLayout )
    m_furnitureLayouts.emplace(
        model, std::make_shared<const engine::FragmentLayout>( std::move( layout ) ) );
  body.setFragmentLayout( m_furnitureLayouts.at( model ) );
  if ( model != Model::Table )
    body.setCollision( { { .offset = { 0, 0, bounds.z * .5F },
                           .halfExtent = bounds * .5F } } );
  addDamageObject( std::move( body ), rules, { 0, 0, 1.F },
                   { 1.80F, 1.80F, 1.55F } );
}

auto Game::initialize( engine::Engine& engine ) -> void
{
  m_engine = &engine;
  reset();
}

auto Game::addTree( engine::ObjectId id, glm::vec2 position ) -> void
{
  auto& body = createObject( id );
  body.setPosition( { position, 0 } );
  body.setCollision( { { .offset = { 0, 0, 1.3F },
                         .halfExtent = { .26F, .26F, 1.3F } } } );
  engine::GameObject visual;
  visual.setId( 7000000U + id );
  visual.setModel( m_models[ Model::Tree ] );
  const auto v =
      .5F + .5F * std::sin( position.x * 2.17F + position.y * 1.39F );
  visual.setScale( { 1, 1, .89F + v * .23F } );
  visual.setRotation( { position.x * .4F, 0, 0 } );
  visual.setTint( { .79F + .16F * v, .85F + .12F * v, .75F + .14F * v, 0 } );
  body.attach( std::move( visual ) );
  body.setVisualBounds( { .center = { 0, 0, 3 }, .extent = { 3, 3, 3.5F } } );
}

auto Game::addShrub( engine::ObjectId id, glm::vec2 position ) -> void
{
  auto& body = createObject( id );
  body.setPosition( { position, 0 } );
  for ( int i = -1; i < 8; ++i )
  {
    engine::GameObject part;
    part.setId( 2000000U + id * 10U + static_cast<engine::ObjectId>( i + 1 ) );
    part.setModel( m_models[ i < 0 ? Model::Shrub : Model::Grass ] );
    const auto angle = i < 0 ? position.y : static_cast<float>( i ) * 2.39996F;
    if ( i >= 0 )
      part.setPosition(
          { direction( angle ) * ( .65F + .17F * static_cast<float>( i ) ),
            0 } );
    part.setRotation( { angle, 0, 0 } );
    part.setScale(
        glm::vec3{ i < 0 ? .72F + .18F * std::sin( position.x )
                         : .65F + .13F * static_cast<float>( i % 4 ) } );
    part.setTint( i < 0 ? glm::vec4{ .83F, .90F, .70F, 0 }
                        : glm::vec4{ .89F, .94F, .72F, 0 } );
    body.attach( std::move( part ) );
  }
  body.setVisualBounds( { .center = { 0, 0, .85F }, .extent = { 2.8F, 2.8F, 1.1F } } );
}

auto Game::addHouse( engine::ObjectId id, glm::vec2 center ) -> void
{
  auto& body = createObject( id );
  body.setPosition( { center, 0 } );
  auto next = 3000000U + id * 64U;
  const auto piece = [ & ]( glm::vec3 pos, glm::vec3 size, glm::vec3 rotation,
                            engine::MaterialID material, glm::vec4 tint ) -> void
  {
    attachPrimitive( body, next++, pos - body.position(), size, rotation,
                     material, tint );
  };
  piece( { center, -.015F }, { 12, 12, .03F }, { 0, 0, 0 }, 2U, { 1, 1, 1, 0 } );
  const bool woodenRoof = center.x < -20.0F || center.y > 20.0F;
  for ( const float side : { -1.0F, 1.0F } )
  {
    const engine::MaterialID roof = woodenRoof ? 39U : ( side > 0 ? 7U : 16U );
    piece( { center.x, center.y + side * 3.1F, 3.95F }, { 12.7F, 6.65F, .20F },
           { 0, 0, -side * .37F }, roof, { 1, 1, 1, 0 } );
    piece( { center.x, center.y + side * 6.19F, 2.77F }, { 12.8F, .19F, .23F },
           { 0, 0, 0 }, 14U, { .61F, .46F, .35F, 0 } );
  }
  piece( { center, 5.16F }, { 12.9F, .34F, .23F }, { 0, 0, 0 }, 14U,
         { .84F, .74F, .62F, 0 } );
  piece( { center.x + 3, center.y + 2, 4.81F }, { .88F, .90F, 2.5F },
         { 0, 0, 0 }, 38U, { .94F, .91F, .87F, 0 } );
  piece( { center.x + 3, center.y + 2, 6.10F }, { 1.10F, 1.12F, .15F },
         { 0, 0, 0 }, 38U, { .73F, .69F, .62F, 0 } );
  for ( const float x : { -6.0F, 6.0F } )
  {
    for ( int course = 0; course < 16; ++course )
    {
      const float fraction = ( static_cast<float>( course ) + .5F ) / 16.0F;
      piece( { center.x + x, center.y, wallHeight + fraction * 2.35F },
             { wallThickness, 12.0F * ( 1.0F - fraction ), 2.35F / 16.0F },
             { 0, 0, 0 }, 1U, { 1, 1, 1, 0 } );
    }
  }
  body.setVisualBounds( { .center = { 0, 0, 3.2F }, .extent = { 6.7F, 6.7F, 3.3F } } );
}

auto Game::populateOutskirts( engine::ObjectId& nextId ) -> void
{
  for ( const auto& center : outposts )
  {
    addHouse( nextId++, center );
    addWall( center + glm::vec2{ -6, -6 }, center + glm::vec2{ -6, 6 } );
    addWall( center + glm::vec2{ 6, -6 }, center + glm::vec2{ 6, 6 } );
    addWall( center + glm::vec2{ -6, 6 }, center + glm::vec2{ 6, 6 } );
    addWall( center + glm::vec2{ -6, -6 }, center + glm::vec2{ -1, -6 } );
    addWall( center + glm::vec2{ 1, -6 }, center + glm::vec2{ 6, -6 } );
    addFurniture( nextId++, center + glm::vec2{ -3, 3 }, Model::Bed, 0 );
    addFurniture( nextId++, center + glm::vec2{ 2, -2 }, Model::Table,
                  center.x * .04F );
    addFurniture( nextId++, center + glm::vec2{ 3, 4 }, Model::Cabinet, 0 );
    addLamp( nextId++, center + glm::vec2{ -3, 1.5F } );
    addTree( nextId++, center + glm::vec2{ 6.8F, -6.8F } );
    // Independent exterior light, selected even when the tree is offscreen.
    addLight( nextId++, { center + glm::vec2{ 6.8F, -6.8F }, 2.4F }, 8,
                  { .4F, .65F, .83F, 2.1F } );
  }
  // Seeded groves leave both tracks and all doorways clear.
  for ( int x = -10; x < 10; ++x )
  {
    for ( int y = -10; y < 10; ++y )
    {
      const glm::vec2 pos{ 8.0F * static_cast<float>( x ) + 1 + random() * 6,
                           8.0F * static_cast<float>( y ) + 1 + random() * 6 };
      if ( std::abs( pos.x ) < 4 || std::abs( pos.y ) < 4 ||
           ( std::abs( pos.x ) < 19 && std::abs( pos.y ) < 18 ) )
        continue;
      if ( std::ranges::any_of( outposts,
                                [ & ]( glm::vec2 center ) -> bool
                                {
                                  return glm::length( center - pos ) < 11;
                                } ) )
        continue;
      if ( random() < .63F ) addTree( nextId++, pos );
      addShrub( nextId++,
                pos + glm::vec2{ random() * 3 - 1.5F, random() * 3 - 1.5F } );
    }
  }
}

auto Game::registerColliders() -> void
{
  m_contact = 0;
  m_shapeTests = 0;
  const auto addBoundary = [ this ]( engine::ObjectId id, glm::vec3 pos,
                                     glm::vec3 half ) -> void
  {
    auto& body = createObject( id );
    body.setSceneVisible( false );
    body.setPosition( pos );
    body.setCollision( { { .halfExtent = half } } );
  };
  engine::ObjectId id = propBase;
  for ( const auto& pos : { glm::vec2{ 3, -3 }, glm::vec2{ 10, 3 } } )
    addFurniture( id++, pos, Model::Bed, 0.0F );
  for ( const auto& pos : { glm::vec2{ 4, 4 }, glm::vec2{ 10, -4 } } )
    addFurniture( id++, pos, Model::Couch, 0.0F );
  for ( const auto& pos : { glm::vec2{ 2, -5 }, glm::vec2{ 12, 5 } } )
    addFurniture( id++, pos, Model::Cabinet, 0.0F );
  for ( const auto& pos :
        { glm::vec2{ -8.5F, 3.0F }, glm::vec2{ -6.0F, 7.0F },
          glm::vec2{ -.5F, 8.0F }, glm::vec2{ 15.5F, 5.0F },
          glm::vec2{ 8.5F, -8.5F }, glm::vec2{ -8.5F, -8.0F } } )
    addTree( id++, pos );
  for ( const auto& pos : { glm::vec2{ 3.5F, 5.2F }, glm::vec2{ -4.8F, -6.5F },
                            glm::vec2{ 5.0F, -2.5F } } )
  {
    addFurniture( id++, pos, Model::Table, .12F );
  }
  addFurniture( id++, { 5.8F, -2.2F }, Model::Stool, .2F );
  addLamp( id++, { 1.55F, -.42F } );
  addLamp( id++, { 1.85F, 3.25F } );
  addLamp( id++, { 10.0F, 1.70F } );
  for ( const auto& pos :
        { glm::vec2{ -9, 4 }, glm::vec2{ -7, 7 }, glm::vec2{ -1, 8 },
          glm::vec2{ 14.5F, 5 }, glm::vec2{ 8, -9 }, glm::vec2{ -9, -8 },
          glm::vec2{ 2, 7.2F }, glm::vec2{ 12, -7.4F }, glm::vec2{ -4, -8 },
          glm::vec2{ 15, -3 } } )
    addShrub( id++, pos );
  addHouse( farmhouseId, farmhouseCenter );
  populateOutskirts( id );
  for ( const float sign : { -1.0F, 1.0F } )
  {
    addBoundary( id++, { sign * ( worldEdge + .5F ), 0, 2 },
         { .5F, worldEdge + 1, 2 } );
    addBoundary( id++, { 0, sign * ( worldEdge + .5F ), 2 },
         { worldEdge + 1, .5F, 2 } );
  }
  for ( std::size_t i = 0; i < m_enemies.size(); ++i )
  {
    const auto enemyId = enemyBase + static_cast<engine::ObjectId>( i );
    auto& body = m_level->object( enemyId );
    if ( !m_engine->findFreePosition( body, { 0, .32F, 0 }, 24 ) )
    {
      std::cerr << "Invalid initial enemy collider " << enemyId << '\n';
      continue;
    }
    engine::GameObject visual;
    visual.setId( 8000000U + enemyId );
    auto nextPart = 4000000U + static_cast<engine::ObjectId>( i ) * 10U;
    const auto limb = [ & ]( Model model, glm::vec3 position, glm::vec3 size,
                             float pitch, glm::vec4 tint ) -> void
    {
      engine::GameObject part;
      part.setId( nextPart++ );
      part.setModel( m_models[ static_cast<std::size_t>( model ) ] );
      part.setPosition( position );
      part.setScale( size );
      part.setRotation( { 0, pitch, 0 } );
      part.setTint( tint );
      visual.attach( std::move( part ) );
    };
    constexpr std::array<glm::vec4, 4> coats{ { { .55F, .47F, .36F, 0 },
                                                { .43F, .48F, .49F, 0 },
                                                { .55F, .39F, .31F, 0 },
                                                { .43F, .49F, .36F, 0 } } };
    const auto coat =
        coats.at( static_cast<std::size_t>( body.id() ) % coats.size() );

    limb( Model::ActorTorso, { 0, 0, .88F }, { .48F, .62F, .70F }, 0, coat );
    limb( Model::EnemyHead, { .07F, 0, 1.42F }, { .38F, .42F, .44F }, 0,
          { .76F, .72F, .52F, 0 } );
    for ( int leg = 0; leg < 2; ++leg )
      limb( Model::ActorLeg, {}, { .23F, .24F, .68F }, 0,
            { .51F, .45F, .4F, 0 } );
    for ( const float sign : { -1.F, 1.F } )
      limb( Model::ActorForearm, { .17F, sign * .34F, 1.04F },
            { .60F, .18F, .20F }, -.15F, { .68F, .63F, .46F, 0 } );
    animateLimbs( visual, 0, body.position().x );

    if ( i < enemyLightColors.size() )
      attachLight( visual, nextPart, { .22F, 0, 1.12F }, 5.F,
                   enemyLightColors.at( i ) );
    body.attach( std::move( visual ) );
    body.snapshot();
    body.setCollisionEnabled( true );
    body.setSceneVisible( true );
    body.setVisualBounds( { .center = { 0, 0, .85F },
                            .extent = { .95F, .95F, .95F },
                            .includeHierarchy = false } );
    body.setUpdateMode( i < enemyLightColors.size() ? engine::UpdateMode::Always
                                                  : engine::UpdateMode::Nearby );
  }
}

auto Game::moveActor( engine::ObjectId id, glm::vec2 step ) -> void
{
  const auto result = m_engine->moveObject( m_level->object( id ), { step, 0 } );
  m_shapeTests += result.shapeTests;
  if ( id == playerId && result.contact ) m_contact = result.contact;
}

auto Game::cut( float angle ) -> void
{
  const auto d = direction( angle );
  const auto end = player().xy() + d * ( .9F + m_sawLength );
  const auto start = player().xy() + d * .30F;
  const auto segment = end - start;
  const auto distance = [ & ]( glm::vec2 point ) -> float
  {
    const auto t = std::clamp(
        glm::dot( point - start, segment ) / glm::dot( segment, segment ), 0.0F,
        1.0F );
    return glm::length( point - start - segment * t );
  };
  for ( const auto id : m_active )
  {
    auto& enemy = m_enemies.at( id - enemyBase );
    auto& body = m_level->object( id );
    if ( enemy.alive && distance( body.xy() ) < .60F )
    {
      enemy.alive = false;
      body.setCollisionEnabled( false );
      body.setVisualBounds( { .center = { 0, 0, .05F },
                              .extent = { .95F, .95F, .1F },
                              .includeHierarchy = false } );
      body.setUpdateMode( engine::UpdateMode::Static );
      body.setLightsEnabled( false );
      body.snapshot();
      --m_remaining;
      m_effects.emit( ParticleType::Blood, { body.xy(), .9F }, 110 );
      m_effects.emit( ParticleType::Bone, { body.xy(), .85F }, 24 );
      m_bleeding.emplace_back( ParticleType::Blood, 90.0F, 1.1F,
                               glm::vec3{ body.xy(), .65F } );
    }
  }
  // Use one query for every prepared fragment, regardless of render asset
  // origin.
  const engine::CompoundCollider blade{
      .id = playerId,
      .position = { start, .80F },
      .shapes = { { .halfExtent = { .24F, .24F, .85F } } } };
  const auto hits = m_engine->damageContacts( blade, { end, .80F } );
  if ( hits.empty() ) return;
  std::set<engine::ObjectId> owners;
  for ( const auto& hit : hits ) owners.insert( hit.objectId );
  for ( const auto id : owners )
  {
    auto& body = m_level->object( id );
    const auto& rules = m_damageRules.at( id );
    bool changed = false;
    const auto destroy = [ & ]( std::size_t fragmentIndex ) -> void
    {
      if ( !body.destroyFragment( fragmentIndex ) ) return;
      const auto& fragment = body.fragments().at( fragmentIndex );
      changed = true;
      ++m_destroyed;
      if ( rules.kind == DamageKind::Lamp )
      {
        --m_lamps;
        body.clearAttachments();
      }
      if ( rules.kind == DamageKind::Glass ) body.clearAttachments();
      const auto center =
          glm::vec3{ body.localTransform() *
                     glm::vec4{ fragment.collider.offset, 1.F } };
      if ( body.model() ) ++m_furnitureDestroyed;
      // A wall breach removes many small cells; scale the effect budget
      // accordingly, without changing furniture and lamp effects.
      m_effects.emit( ParticleType::Debris, center, rules.kind == DamageKind::Wall ? 4 : 18,
                      fragment.debrisMaterial );
      m_effects.emit( ParticleType::Spark, center, rules.kind == DamageKind::Wall ? 5 : 24 );
    };
    // Select against the stable collider/fragment projection before removing
    // any part. The existing game-specific selection formulas are unchanged.
    std::vector<std::size_t> selected;
    body.visitSurvivingFragments(
        [ & ]( std::size_t fragmentIndex, std::size_t index,
                const engine::Fragment& fragment ) -> void
        {
          if ( rules.kind == DamageKind::Wall )
          {
            const auto center = body.position() + fragment.collider.offset;
            const auto top = center.z + fragment.collider.halfExtent.z;
            if ( top > breachClearance + .001F ) return;
            // A broad lower opening, narrower shoulders and a rough top edge.
            // Selection is tied to the actual blade sweep, not the last removed
            // neighbor, so holding still cannot recursively eat the whole wall.
            const auto shoulder = top > 2.0F + .001F   ? .42F
                                  : top > 1.6F + .001F ? .63F
                                                       : .73F;
            const auto irregularity =
                .075F *
                std::sin( center.x * 17.0F + center.y * 13.0F + center.z * 11.0F );
            if ( distance( { center.x, center.y } ) > shoulder + irregularity )
              return;
          }
          else if ( !std::ranges::any_of(
                        hits,
                        [ & ]( const engine::CollisionHit& hit ) -> bool
                        {
                          return hit.objectId == body.id() &&
                                 hit.targetShape == index;
                        } ) )
            return;
          selected.push_back( fragmentIndex );
        } );
    for ( const auto fragmentIndex : selected ) destroy( fragmentIndex );
    if ( changed )
    {
      // Simple support failure, not rigid-body physics. An inaccessible upper
      // part must not float forever once the cabinet carcass is gone.
      if ( rules.dependentStart < body.fragments().size() &&
           !body.fragmentAlive( 0 ) )
        for ( std::size_t i = rules.dependentStart;
              i < body.fragments().size(); ++i )
          destroy( i );
      m_effects.removeUnsupported( m_engine->damageSurfaces(), body.id() );
    }
  }
}

auto Game::update( double deltaTime, engine::EventQueue& events ) -> void
{
  using engine::Key;
  engine::Event event{};
  while ( events.pop( event ) )
  {
    if ( event.key == Key::Escape && event.pressed )
    {
      m_engine->terminate();
    }
    else if ( event.key == Key::ReleaseAll )
    {
      m_pressed.clear();
      m_pressOrder.clear();
    }
    else if ( event.pressed )
    {
      if ( event.key == Key::Space && !m_pressed.contains( Key::Space ) )
      {
        ++m_attacks;
      }
      const bool newPress = m_pressed.insert( event.key ).second;
      if ( newPress )
      {
        m_pressOrder.push_back( event.key );
      }
      if ( event.key == Key::R )
      {
        reset();
      }
      if ( event.key == Key::N && newPress )
      {
        m_normalMapping = !m_normalMapping;
      }
      if ( event.key == Key::V && newPress )
      {
        m_surfaceDetails = !m_surfaceDetails;
      }
      if ( event.key == Key::K && newPress ) m_showColliders = !m_showColliders;
      if ( event.key == Key::G && newPress ) m_animationBlending = !m_animationBlending;
      if ( event.key == Key::B )
      {
        m_effects.emit( ParticleType::Spark, { player().xy(), .9F }, 5000 );
        m_effects.emit( ParticleType::Debris, { player().xy(), .6F }, 2000 );
      }
    }
    else
    {
      m_pressed.erase( event.key );
      std::erase( m_pressOrder, event.key );
    }
  }

  const auto dt = static_cast<float>( deltaTime );
  // Snapshot once before movement. Registry mutations affect the next query.
  m_camera.setTarget( { player().xy(), .6F } );
  m_active = m_engine->activeObjects( m_camera );
  player().snapshot();
  auto& playerVisual = player().child( 0 );
  m_previousSawAngle = m_sawAngle;
  m_time += dt;
  const auto fireStrength = 3.9F + .45F * std::sin( m_time * 7.0F ) +
                            .25F * std::sin( m_time * 13.0F );
  m_level->object( campfireLightId ).setLight(
      { .radius = 5.F, .colorStrength = { 1.F, .46F, .13F, fireStrength } } );
  m_contact = 0;
  m_shapeTests = 0;
  // Resolve held keys independently per screen axis in physical press order.
  glm::vec2 movement{};
  for ( const auto key : m_pressOrder )
  {
    if ( key == Key::Right || key == Key::D )
    {
      movement.x = 1.0F;
    }
    else if ( key == Key::Left || key == Key::A )
    {
      movement.x = -1.0F;
    }
    else if ( key == Key::Up || key == Key::W )
    {
      movement.y = 1.0F;
    }
    else if ( key == Key::Down || key == Key::S )
    {
      movement.y = -1.0F;
    }
  }
  const auto previousPosition = player().xy();
  if ( glm::dot( movement, movement ) > .01F )
  {
    // Input is relative to the camera's ground-plane right direction.
    auto right = glm::vec2{ m_camera.right() };
    if ( glm::dot( right, right ) < 1.e-6F ) right = { 1, 0 };
    right = glm::normalize( right );
    const glm::vec2 forward{ -right.y, right.x };
    movement = glm::normalize( right * movement.x + forward * movement.y );
    m_targetFacing = std::atan2( movement.y, movement.x );
    playerVisual.setRotation(
        { turn( playerVisual.yaw(), m_targetFacing, dt * 23.0F ), 0, 0 } );
    const auto step = movement * dt * 8.0F;
    moveActor( playerId, step );
    m_walk += dt * 19.0F;
  }
  else
  {
    m_walk = turn( m_walk, 0.0F, dt * 10.0F );
  }
  const auto displacement = player().xy() - previousPosition;
  playerVisual.child( 3 ).advanceAnimation(
      glm::dot( displacement, displacement ) > 1.e-6F ? "Jog_Fwd_Loop" : "Idle_Loop",
      dt, m_animationBlending ? .18F : 0.F );
  m_sawLength = std::clamp(
      m_sawLength + dt * 2.0F *
                        ( static_cast<float>( m_pressed.contains( Key::E ) ) -
                          static_cast<float>( m_pressed.contains( Key::Q ) ) ),
      .6F, 3.8F );
  const bool heldSaw = m_pressed.contains( Key::Space );
  m_deploy =
      std::clamp( m_deploy + dt * ( heldSaw ? 9.0F : -7.0F ), 0.0F, 1.0F );
  m_cutting = heldSaw && m_deploy > .85F;
  playerVisual.child( 2 ).setLight(
      { .radius = 5.5F, .colorStrength = { 1, .36F, .06F, m_cutting ? 8.5F : 0.F } } );
  m_sawAngle = turn( m_sawAngle, playerVisual.yaw(), dt * 16.0F );
  m_sawHeight = std::lerp( .63F, .98F, m_deploy );
  constexpr float bob = 0.F; // Skeletal locomotion supplies body motion.
  playerVisual.setPosition( { 0, 0, bob } );
  const auto relative = m_sawAngle - playerVisual.yaw();
  const auto blade =
      std::lerp( std::min( m_sawLength, .93F ), m_sawLength, m_deploy );
  const auto vibration = m_cutting ? std::sin( m_walk * 24.F ) * .012F : 0.F;
  if ( m_deploy < .05F )
    playerVisual.setChildPose( 0, { -.5F, 0, .70F }, { 0, -pi * .5F, 0 },
                           glm::vec3{ 1.17F } );
  else
    playerVisual.setChildPose(
        0, { direction( relative ) * .28F, m_sawHeight + vibration },
        { relative, 0, 0 }, { blade + .78F, 1.17F, 1.17F } );
  playerVisual.setChildPose( 1, { 0, 0, 2.F - bob }, {}, glm::vec3{ 1.F } );
  playerVisual.setChildPose(
      2, { direction( relative ) * ( 1.F + m_sawLength ), 1.4F - bob }, {},
      glm::vec3{ 1.F } );
  if ( m_cutting )
  {
    for ( int i = 1; i <= 4; ++i )
    {
      cut( std::lerp( m_previousSawAngle, m_sawAngle,
                      static_cast<float>( i ) * .25F ) );
    }
  }
  for ( const auto id : m_active )
  {
    const auto& enemy = m_enemies.at( id - enemyBase );
    auto& body = m_level->object( id );
    body.snapshot();
    if ( !enemy.alive ) continue;
    auto& visual = body.child( 0 );
    const auto step =
        enemy.patrol * ( std::cos( m_time * .8F + enemy.phase ) * dt );
    if ( glm::dot( step, step ) > .000001F )
    {
      visual.setRotation( { std::atan2( step.y, step.x ), 0, 0 } );
      moveActor( body.id(), step );
    }
    animateLimbs( visual, m_time, body.position().x );
  }
  m_sawEmitter.setOffset( { 1.0F + m_sawLength, 0, m_sawHeight } );
  m_sawEmitter.setPose( { player().xy(), 0 }, m_sawAngle );
  if ( m_cutting ) m_sawEmitter.advance( m_effects, dt );
  m_camera.setTarget( { player().xy(), .6F } );
  const auto chimney = glm::vec3{ farmhouseCenter, 0 } + chimneyOffset;
  m_chimneyEmitter.setPose( chimney, 0.0F );
  if ( roofVisible( farmhouseCenter, player().xy() ) &&
       engine::CameraView{ m_camera, m_engine->aspectRatio() }
           .overlaps( chimney, { 1, 1, 1 }, 10 ) )
    m_chimneyEmitter.advance( m_effects, dt );
  m_campfireSmoke.setPose( { campfirePosition, .62F }, 0.0F );
  if ( engine::CameraView{ m_camera, m_engine->aspectRatio() }
           .overlaps( { campfirePosition, .62F }, { 1, 1, 1 }, 10 ) )
    m_campfireSmoke.advance( m_effects, dt );
  for ( auto& emitter : m_bleeding ) emitter.advance( m_effects, dt );
  std::erase_if( m_bleeding,
                 []( const ParticleEmitter& emitter ) -> bool
                 {
                   return emitter.expired();
                 } );
  m_effects.update( m_engine->damageSurfaces(), dt );
  if ( ++m_reportTicks >= 5 )
  {
    m_reportTicks = 0;
    recordEffectsState( static_cast<int>( m_effects.particleCount() ),
                        static_cast<int>( m_effects.decalCount() ),
                        static_cast<int>( m_effects.surfaceDecalCount() ),
                        static_cast<int>( m_bleeding.size() + 3U ),
                        static_cast<int>( m_selectedLights ),
                        m_furnitureDestroyed, m_lamps, m_enemyLights );
    recordCollisionState( m_contact, static_cast<unsigned int>( m_shapeTests ),
                          m_showColliders ? 1 : 0 );
    recordIsoState( player().xy().x, player().xy().y, m_destroyed,
                    static_cast<int>( m_effects.particleCount() ), m_sawLength,
                    m_attacks, m_remaining, static_cast<int>( m_cutting ),
                    static_cast<int>( m_animationBlending ) );
  }
}

auto Game::drawOwner( engine::RenderQueue& queue, const engine::GameObject& body,
                      glm::vec2 camera ) const -> void
{
  const auto id = body.id();
  if ( id >= enemyBase && id < enemyBase + m_enemies.size() &&
       !m_enemies.at( id - enemyBase ).alive )
  {
    const auto ep = glm::vec2{ body.interpolatedPosition( queue.alpha() ) };
    shape( queue, engine::Mesh::Quad, { ep, .025F }, { 1.35F, 1.1F, 1.F },
           { ep.x, 0, 0 }, 10U, { 1, 1, 1, 0 } );
    return;
  }
  const bool showCover = m_damageRules.contains( id ) ||
                         roofVisible( body.xy(), camera );
  body.submitHierarchy( queue,
      [ showCover ]( const engine::GameObject& part ) -> bool
      {
        return showCover || !part.primitive() || part.position().z < 0;
      } );
}

auto Game::addLight( engine::ObjectId id, glm::vec3 position, float radius,
                     glm::vec4 color ) -> void
{
  auto& light = createObject( id );
  light.setSceneVisible( false );
  light.setPosition( position );
  light.setLight( { .radius = radius, .colorStrength = color } );
}

auto Game::selectLights( engine::RenderQueue& queue ) -> void
{
  m_enemyLights = 0;
  for ( std::size_t i = 0; i < enemyLightColors.size(); ++i )
    if ( m_enemies.at( i ).alive ) ++m_enemyLights;
  m_selectedLights = m_engine->submitLevelLights( queue );
}

auto Game::draw( engine::RenderQueue& queue ) -> void
{
  const auto alpha = queue.alpha();
  const auto p = glm::vec2{ player().interpolatedPosition( alpha ) };
  auto camera = m_camera;
  camera.setTarget( { p, 0.6F } );
  queue.setCamera( camera );
  queue.setNormalMapping( m_normalMapping );
  box( queue, { 0, 0, -.13F }, { 208, 208, .24F }, { 0, 0, 0 }, 5U,
       { 1, 1, 1, 0 } );
  const engine::CameraView view{ queue.camera(), queue.aspectRatio() };
  const auto draws = m_engine->submitLevel( queue,
      [ & ]( const engine::GameObject& body ) -> void { drawOwner( queue, body, p ); } );
  if ( view.overlaps( { campfirePosition, .5F }, { 1, 1, 1 } ) )
    drawCampfire( queue, campfirePosition, m_time );
  if ( m_surfaceDetails && view.overlaps( { 3, 0, 0 }, { 16, 12, 1 } ) )
    drawSurfaceDetails( queue );
  player().submitHierarchy( queue );
  const auto hiddenOwner =
      roofVisible( farmhouseCenter, p ) ? engine::ObjectId{} : farmhouseId;
  m_effects.draw( queue, m_engine->damageSurfaces(), alpha, hiddenOwner );
  if ( m_showColliders ) m_engine->submitCollisionDebug( queue, m_contact, 4U );
  selectLights( queue );
  recordWorldState( static_cast<int>( draws.total ),
                    static_cast<int>( m_active.size() ),
                    static_cast<int>( draws.visible ),
                    static_cast<int>( draws.shadowOnly ), p.x, p.y );
}

auto Game::terminate() -> void
{
  m_pressed.clear();
  m_pressOrder.clear();
  m_level.reset();
  m_engine = nullptr;
}
}  // namespace game
