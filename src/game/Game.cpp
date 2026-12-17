#include "game/Game.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <set>
#include <utility>

#include "engine/CollisionHandler.h"
#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/GameObject.h"
#include "engine/IsoView.h"
#include "engine/Model3D.h"
#include "engine/RenderQueue.h"
#include "game/Models.h"
#include "game/SceneEffects.h"
#include "game/SceneIndex.h"

extern "C" auto recordWorldState( int total, int active, int visible,
                                  int shadows, float x, float y ) -> void;
extern "C" auto recordCollisionState( unsigned int contact, unsigned int tests,
                                      int visible ) -> void;
extern "C" auto recordEffectsState( int particles, int decals, int wallDecals,
                                    int emitters, int lights, int furniture,
                                    int lamps, int enemyLights ) -> void;
extern "C" auto recordIsoState( float x, float y, int destroyed, int particles,
                                float length, int attacks, int remaining,
                                int active ) -> void;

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
            glm::vec3 scale, glm::vec4 rotationMaterial, glm::vec4 color )
    -> void
{
  queue.add( mesh, { .position = position,
                     .scale = scale,
                     .rotationMaterial = rotationMaterial,
                     .color = color } );
}

auto box( engine::RenderQueue& queue, glm::vec3 position, glm::vec3 scale,
          glm::vec4 material, glm::vec4 color ) -> void
{
  shape( queue, engine::Mesh::Box, position, scale, material, color );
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
           { .31F, .23F, .18F }, { angle, 0, 0, 38 }, { .61F, .59F, .54F, 0 } );
  }
  for ( int index = 0; index < 4; ++index )
  {
    const auto angle = static_cast<float>( index ) * pi * .25F;
    box( queue, { center, .13F + .025F * static_cast<float>( index ) },
         { .72F, .14F, .13F }, { angle, 0, 0, 8 }, { .34F, .24F, .17F, 0 } );
  }
  // A single continuous, animated flame silhouette; local Y points up the
  // fixed ISO view. The raw-UV effect selector carries phase in color.a.
  queue.addTransparent( { .position = { center, .63F },
                          .scale = { .88F, 1.19F, 1 },
                          .rotationMaterial = { pi * .25F, 0, .815F, 80 },
                          .color = { 1, 1, 1, std::fmod( time, 1024.0F ) } } );
}

// The same transparent artwork can be placed independently on any flat floor.
auto drawSurfaceDetails( engine::RenderQueue& queue ) -> void
{
  const engine::IsoView view{ queue.camera(), queue.aspectRatio() };
  struct SurfaceDetail
  {
    glm::vec2 position;
    glm::vec2 size;
    float angle;
    float material;
  };
  constexpr float leaves = 30.0F;
  constexpr float gravel = 31.0F;
  constexpr float dirt = 32.0F;
  constexpr float scuffs = 33.0F;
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
           { detail.size, 1.0F }, { detail.angle, 0.0F, 0.0F, detail.material },
           { 1.0F, 1.0F, 1.0F, 0.0F } );
  }
}

auto modelPart( engine::RenderQueue& queue, Model model, glm::vec3 position,
                glm::vec3 scale, glm::vec4 rotation, glm::vec4 color ) -> void
{
  queue.addModel( model, { .position = position,
                           .scale = scale,
                           .rotationMaterial = rotation,
                           .color = color } );
}

auto submitHierarchy( engine::RenderQueue& queue,
                      const engine::GameObject& root ) -> void
{
  root.visit(
      glm::mat4{ 1.F }, queue.alpha(),
      [ &queue ]( const engine::GameObject& part, const glm::mat4& world ) -> void
      {
        if ( part.model() )
          queue.addModel( part.model()->id,
                          { .position = glm::vec3{ world[ 3 ] },
                            .color = part.tint(),
                            .world = world } );
      } );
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
  Breakable wall;
  wall.body.setId( wallBase +
                   static_cast<engine::ObjectId>( m_breakables.size() ) );
  wall.body.setPosition( { ( start + end ) * .5F, bottom + height * .5F } );
  wall.boundsSize = scale + glm::vec3{ std::abs( delta.x - step.x ),
                                       std::abs( delta.y - step.y ), 0 };
  wall.wall = true;
  const auto top = bottom + height;
  const auto firstCourse =
      static_cast<int>( std::floor( bottom / wallCourse ) );
  const auto lastCourse = static_cast<int>( std::ceil( top / wallCourse ) );
  wall.fragments.reserve(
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
      wall.fragments.push_back(
          { .collider = { .offset = center - wall.body.position(),
                          .halfExtent = half } } );
    }
  }
  m_breakables.push_back( std::move( wall ) );
}

auto Game::addWindow() -> void
{
  // Real wall opening and a separately destructible, transparent pane.
  addWall( { 1, -6 }, { 1, 2.5F } );
  addWall( { 1, 4 }, { 1, 6 } );
  addWall( { 1, 2.5F }, { 1, 4 }, 0.0F, 1.0F );
  addWall( { 1, 2.5F }, { 1, 4 }, 2.1F, .7F );
  Breakable pane;
  pane.body.setId( wallBase +
                   static_cast<engine::ObjectId>( m_breakables.size() ) );
  pane.body.setPosition( { 1, 3.25F, 1.55F } );
  pane.boundsSize = { .045F, 1.5F, 1.1F };
  pane.glass = true;
  pane.fragments.push_back(
      { .collider = { .halfExtent = pane.boundsSize * .5F },
        .material = 3.0F } );
  m_breakables.push_back( std::move( pane ) );
}

auto Game::addLamp( engine::ObjectId id, glm::vec2 position ) -> void
{
  const glm::vec3 size{ .44F, .44F, lampHeight };
  Breakable lamp;
  lamp.body.setId( id );
  lamp.body.setPosition( { position, lampHeight * .5F } );
  lamp.boundsSize = size;
  lamp.lamp = true;
  lamp.fragments.push_back(
      { .collider = { .halfExtent = size * .5F }, .material = 4.0F } );
  engine::GameObject source;
  source.setId( 1000000U + id );
  source.setPosition( { 0, 0, 1.30F - lampHeight * .5F } );
  const engine::LightProperties3D light{
      .radius = 7.0F, .colorStrength = { 1.0F, .66F, .30F, 4.0F } };
  source.setLight( light );
  const auto world = source.worldTransform( lamp.body.localTransform() );
  m_lights.set( source.id(), glm::vec3{ world[ 3 ] }, light.radius,
                light.colorStrength );
  lamp.body.attach( std::move( source ) );
  m_breakables.push_back( std::move( lamp ) );
  ++m_lamps;
}

auto Game::addFurniture( engine::ObjectId id, glm::vec2 pos, Model model,
                         float yaw ) -> void
{
  Breakable object;
  object.body.setId( id );
  object.body.setPosition( { pos, 0 } );
  object.fineWhenIntact = model == Model::Table;
  if ( model == Model::Cabinet ) object.dependentStart = 0;
  if ( model == Model::Bed ) object.dependentStart = 7;
  object.body.setRotation( { yaw, 0, 0 } );
  object.body.setModel( m_models[ static_cast<std::size_t>( model ) ] );
  object.fragments.reserve( 12 );
  const auto add = [ & ]( Model fragment, glm::vec3 center, glm::vec3 half,
                          float material ) -> void
  {
    const auto c = std::cos( yaw );
    const auto s = std::sin( yaw );
    object.fragments.push_back(
        { .collider = { .offset = { center.x * c - center.y * s,
                                    center.x * s + center.y * c, center.z },
                        .halfExtent = half,
                        .rotation = { yaw, 0, 0 } },
          .model = m_models[ static_cast<std::size_t>( fragment ) ],
          .material = material } );
  };
  if ( model == Model::Table )
  {
    object.boundsSize = { 1.04F, .74F, .785F };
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
    object.boundsSize = { 2.4F, 1.33F, 1.385F };
    object.color = { .87F, .83F, .75F, 0 };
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
    object.boundsSize = { 0.99F, 0.884F, 2.015F };
    object.color = { .85F, .78F, .66F, 0 };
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
    object.boundsSize = { 0.8F, 0.7F, 0.7F };
    object.color = { .73F, .59F, .43F, 0 };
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
    object.boundsSize = { 2.22F, 1.0F, 1.24F };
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
  m_breakables.push_back( std::move( object ) );
}

auto Game::rebuildCollider( Breakable& object ) -> void
{
  engine::CompoundCollider compound{ .id = object.body.id(),
                                     .position = object.body.position(),
                                     .shapes = {} };
  if ( !object.body.damaged() && !object.fineWhenIntact )
  {
    const float z = !object.body.model() ? 0.0F : object.boundsSize.z * .5F;
    compound.shapes.push_back(
        { .offset = { 0, 0, z },
          .halfExtent = object.boundsSize * .5F,
          .rotation = { object.body.rotation().x, 0, 0 } } );
  }
  else
  {
    compound.shapes.reserve( object.fragments.size() );
    for ( std::size_t i = 0; i < object.fragments.size(); ++i )
      if ( object.body.fragmentAlive( i ) )
        compound.shapes.push_back( object.fragments.at( i ).collider );
  }
  object.body.setCollision( compound );
  m_registry.insert( std::move( compound ) );
  engine::CompoundCollider damage{ .id = object.body.id(),
                                   .position = object.body.position(),
                                   .shapes = {} };
  // Intact wall damage queries need only one solid span. After a breach
  // the exact surviving cells are used for both damage and movement.
  if ( object.wall && !object.body.damaged() )
  {
    damage.shapes.push_back( { .halfExtent = object.boundsSize * .5F,
                               .type = engine::CollisionType::NonBlocking } );
  }
  else
  {
    damage.shapes.reserve( object.fragments.size() );
    for ( std::size_t i = 0; i < object.fragments.size(); ++i )
    {
      if ( !object.body.fragmentAlive( i ) ) continue;
      auto collider = object.fragments.at( i ).collider;
      collider.type = engine::CollisionType::NonBlocking;
      damage.shapes.push_back( collider );
    }
  }
  m_damageRegistry.insert( std::move( damage ) );
  if ( object.body.damaged() )
    m_effects.removeUnsupported( m_damageRegistry, object.body.id() );
}

auto Game::drawBreakable( engine::RenderQueue& queue,
                          const Breakable& object ) const -> void
{
  if ( object.lamp )
  {
    if ( !object.body.damaged() )
    {
      const glm::vec3 base{ object.body.position().x, object.body.position().y,
                            0 };
      box( queue, base + glm::vec3{ 0, 0, .07F }, { .39F, .38F, .14F },
           { 0, 0, 0, 4 }, { .33F, .24F, .13F, 0 } );
      box( queue, base + glm::vec3{ 0, 0, .61F }, { .08F, .08F, 1.10F },
           { 0, 0, 0, 4 }, { .45F, .32F, .16F, 0 } );
      shape( queue, engine::Mesh::Sphere, base + glm::vec3{ 0, 0, 1.19F },
             { .46F, .44F, .32F }, { 0, 0, 0, 4 }, { 1.0F, .68F, .32F, .85F } );
    }
    return;
  }
  if ( object.glass )
  {
    if ( !object.body.damaged() )
    {
      const bool alongX = object.boundsSize.x > object.boundsSize.y;
      const auto width = alongX ? object.boundsSize.x : object.boundsSize.y;
      const auto yaw = alongX ? pi * .5F : 0.0F;
      const glm::vec3 tangent =
          alongX ? glm::vec3{ 1, 0, 0 } : glm::vec3{ 0, 1, 0 };
      const glm::vec3 frame = alongX ? glm::vec3{ .075F, .24F, 1.20F }
                                     : glm::vec3{ .24F, .075F, 1.20F };
      const glm::vec3 rail = alongX ? glm::vec3{ width + .12F, .24F, .08F }
                                    : glm::vec3{ .24F, width + .12F, .08F };
      const glm::vec4 timber{ .50F, .41F, .31F, 0 };
      for ( const float offset : { -.5F, 0.0F, .5F } )
      {
        box( queue, object.body.position() + tangent * ( width * offset ),
             frame, { 0, 0, 0, 14 }, timber );
        box( queue,
             object.body.position() +
                 glm::vec3{ 0, 0, object.boundsSize.z * offset },
             rail, { 0, 0, 0, 14 }, timber );
      }
      queue.addTransparent(
          { .position = object.body.position(),
            .scale = { object.boundsSize.z, width, 1 },
            .rotationMaterial = { yaw, pi * .5F, 0, 36 },
            .color = alongX ? glm::vec4{ .85F, .51F, .19F, .46F }
                            : glm::vec4{ .32F, .58F, .64F, .30F } } );
    }
    return;
  }
  if ( !object.body.damaged() )
  {
    if ( !object.body.model() )
      box( queue, object.body.position(), object.boundsSize, { 0, 0, 0, 29 },
           { 1, 1, 1, 0 } );
    else
      queue.addModel(
          object.body.model()->id,
          { .position = object.body.position(),
            .scale = { 1, 1, 1 },
            .rotationMaterial = { object.body.rotation().x, 0, 0, 0 },
            .color = object.color } );
    return;
  }
  for ( std::size_t i = 0; i < object.fragments.size(); ++i )
  {
    if ( !object.body.fragmentAlive( i ) ) continue;
    const auto& fragment = object.fragments.at( i );
    if ( !fragment.model )
      box( queue, object.body.position() + fragment.collider.offset,
           fragment.collider.halfExtent * 2.0F, { 0, 0, 0, fragment.material },
           { 1, 1, 1, 0 } );
    else
      queue.addModel(
          fragment.model->id,
          { .position = object.body.position(),
            .scale = { 1, 1, 1 },
            .rotationMaterial = { object.body.rotation().x, 0, 0, 0 },
            .color = object.color } );
  }
}

auto Game::reset() -> void
{
  m_scene.clear();
  m_active.clear();
  m_trees.clear();
  m_shrubs.clear();
  m_houses.clear();
  m_damageOwners.clear();
  m_lamps = 0;
  m_enemyLights = 0;
  m_reportTicks = 0;
  m_breakables.clear();
  m_effects.clear();
  m_lights.clear();
  m_bleeding.clear();
  m_bleeding.reserve( 55 );
  m_sawEmitter = ParticleEmitter{ ParticleType::Spark, 55.0F };
  m_chimneyEmitter = ParticleEmitter{ ParticleType::Smoke, 14.0F };
  m_chimneyEmitter.setOwner( farmhouseId );
  m_campfireSmoke = ParticleEmitter{ ParticleType::Smoke, 5.0F };
  m_selectedLights = 0;
  m_furnitureDestroyed = 0;
  m_lights.set( 5, { -8.5F, 3.0F, 2.1F }, 6.0F, { .48F, .63F, .85F, 1.3F } );
  m_lights.set( 6, { 9.75F, -6.25F, 1.6F }, 5.0F, { 1.0F, .54F, .18F, 3.2F } );
  m_player = engine::GameObject{};
  m_player.setId( playerId );
  m_player.setPosition( { -2, 0, 0 } );
  m_player.setModel( m_models[ Model::ImportedPlayer ] );
  engine::GameObject tool;
  tool.setId( 900001U );
  tool.setModel( m_models[ Model::ImportedSaw ] );
  tool.setPosition( { -.5F, 0, .70F } );
  tool.setRotation( { 0, -pi * .5F, 0 } );
  tool.setScale( glm::vec3{ 1.17F } );
  m_player.attach( std::move( tool ) );
  attachLight( m_player, 1, { 0, 0, 2 }, 8.F, { 1, .87F, .71F, 2 } );
  attachLight( m_player, 2, { 3.2F, 0, 1.4F }, 5.5F, { 1, .36F, .06F, 8.5F } );
  m_player.snapshot();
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
  Breakable frontPane;
  frontPane.body.setId( wallBase +
                        static_cast<engine::ObjectId>( m_breakables.size() ) );
  frontPane.body.setPosition( { 9.75F, -6, 1.55F } );
  frontPane.boundsSize = { 1.5F, .045F, 1.1F };
  frontPane.glass = true;
  frontPane.fragments.push_back(
      { .collider = { .halfExtent = frontPane.boundsSize * .5F },
        .material = 3.0F } );
  m_breakables.push_back( std::move( frontPane ) );
  addWall( { 1, 6 }, { 13, 6 } );
  addWall( { 1, 0 }, { 5, 0 } );
  addWall( { 7, 0 }, { 13, 0 } );
  addWall( { 7, 0 }, { 7, 2 } );
  addWall( { 7, 4 }, { 7, 6 } );
  const auto spawn = []( glm::vec2 pos ) -> engine::GameObject
  {
    engine::GameObject body;
    body.setPosition( { pos, 0 } );
    return body;
  };
  m_enemies.push_back( { .body = spawn( { -.8F, .12F } ) } );
  for ( const auto& pos :
        { glm::vec2{ 3, -3 }, glm::vec2{ 10, -3 }, glm::vec2{ 4, 3 },
          glm::vec2{ 10, 3 }, glm::vec2{ 11, 4 } } )
  {
    m_enemies.push_back( { .body = spawn( pos ),
                           .patrol = { .9F, 0 },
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
    m_enemies.push_back(
        { .body = spawn( pos ),
          .patrol = i % 2 == 0 ? glm::vec2{ 1.4F, 0 } : glm::vec2{ 0, 1.4F },
          .phase = static_cast<float>( i ) * .83F } );
  }
  m_remaining = static_cast<int>( m_enemies.size() );
  registerColliders();
}

auto Game::initialize( engine::Engine& engine ) -> void
{
  m_engine = &engine;
  reset();
}

auto Game::addTree( engine::ObjectId id, glm::vec2 position ) -> void
{
  auto& body = m_trees[ id ];
  body.setId( id );
  body.setPosition( { position, 0 } );
  body.setModel( m_models[ Model::Tree ] );
  const auto v =
      .5F + .5F * std::sin( position.x * 2.17F + position.y * 1.39F );
  body.setScale( { 1, 1, .89F + v * .23F } );
  body.setRotation( { position.x * .4F, 0, 0 } );
  body.setTint( { .79F + .16F * v, .85F + .12F * v, .75F + .14F * v, 0 } );
  m_registry.insert( { .id = id,
                       .position = { position, 0 },
                       .shapes = { { .offset = { 0, 0, 1.3F },
                                     .halfExtent = { .26F, .26F, 1.3F } } } } );
  m_scene.insert( id, { position, 3 }, { 3, 3, 3.5F }, UpdateMode::Static );
}

auto Game::addShrub( engine::ObjectId id, glm::vec2 position ) -> void
{
  auto& body = m_shrubs[ id ];
  body.setId( id );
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
  m_scene.insert( id, { position, .85F }, { 2.8F, 2.8F, 1.1F },
                  UpdateMode::Static );
}

auto Game::addHouse( engine::ObjectId id, glm::vec2 center ) -> void
{
  auto& body = m_houses[ id ];
  body.setId( id );
  body.setPosition( { center, 0 } );
  m_scene.insert( id, { center, 3.2F }, { 6.7F, 6.7F, 3.3F },
                  UpdateMode::Static );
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
    m_lights.set( nextId++, { center + glm::vec2{ 6.8F, -6.8F }, 2.4F }, 8,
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
  m_registry.clear();
  m_damageRegistry.clear();
  m_contact = 0;
  m_shapeTests = 0;
  const auto add = [ this ]( engine::ObjectId id, glm::vec3 pos, glm::vec3 half,
                             glm::vec3 offset = {}, float yaw = 0.0F ) -> void
  {
    m_registry.insert( { .id = id,
                         .position = pos,
                         .shapes = { { .offset = offset,
                                       .halfExtent = half,
                                       .rotation = { yaw, 0, 0 } } } } );
  };
  add( playerId, { m_player.xy(), 0 }, { .24F, .24F, .76F }, { 0, 0, .8F } );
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
  for ( std::size_t index = 0; index < m_breakables.size(); ++index )
  {
    auto& object = m_breakables.at( index );
    m_damageOwners.emplace( object.body.id(), index );
    rebuildCollider( object );
    auto center = object.body.position();
    auto extent = object.boundsSize * .5F;
    if ( object.body.model() )
    {
      // Include rotated furniture, overhanging meshes and damage variants.
      center.z += 1.0F;
      extent = { 1.75F, 1.75F, 1.5F };
    }
    m_scene.insert( object.body.id(), center, extent + glm::vec3{ .05F },
                    UpdateMode::Static );
  }
  for ( const float sign : { -1.0F, 1.0F } )
  {
    add( id++, { sign * ( worldEdge + .5F ), 0, 2 },
         { .5F, worldEdge + 1, 2 } );
    add( id++, { 0, sign * ( worldEdge + .5F ), 2 },
         { worldEdge + 1, .5F, 2 } );
  }
  for ( std::size_t i = 0; i < m_enemies.size(); ++i )
  {
    auto& enemy = m_enemies.at( i );
    enemy.body.setId( enemyBase + static_cast<engine::ObjectId>( i ) );
    // Initial spawn must not intersect furniture or another actor.
    auto candidate = engine::CompoundCollider{
        .id = enemy.body.id(),
        .position = { enemy.body.xy(), 0 },
        .shapes = { { .offset = { 0, 0, .76F },
                      .halfExtent = { .22F, .22F, .72F } } } };
    for ( int attempt = 0; attempt < 24; ++attempt )
    {
      if ( engine::CollisionHandler::checkOverlap( m_registry, candidate )
               .empty() )
        break;
      candidate.position.y += .32F;
    }
    enemy.body.setPosition( candidate.position );
    if ( i < enemyLightColors.size() )
      attachLight( enemy.body, enemy.body.id(), { .22F, 0, 1.12F }, 5.F,
                   enemyLightColors.at( i ) );
    enemy.body.snapshot();
    m_registry.insert( std::move( candidate ) );
    // Keep an extra tick of travel in visual bounds for interpolation.
    m_scene.insert(
        enemy.body.id(), { enemy.body.xy(), .85F }, { .95F, .95F, .95F },
        i < enemyLightColors.size() ? UpdateMode::Always : UpdateMode::Nearby );
  }
}

auto Game::moveActor( engine::ObjectId id, glm::vec2 step ) -> glm::vec2
{
  auto position = m_registry.objects().at( id ).position;
  glm::vec3 remaining{ step, 0 };
  for ( int iteration = 0; iteration < 3; ++iteration )
  {
    if ( glm::dot( remaining, remaining ) < 1.e-10F ) break;
    const auto target = position + remaining;
    const auto result =
        engine::CollisionHandler::checkMovement( m_registry, id, target );
    m_shapeTests += result.shapeTests;
    position = result.allowedPosition;
    m_registry.move( id, position );
    if ( id == playerId && !result.contacts.empty() )
      m_contact = result.contacts.front().objectId;
    remaining = target - position;
    bool blocked = false;
    for ( const auto& hit : result.contacts )
    {
      if ( hit.type != engine::CollisionType::Blocking ) continue;
      const auto inward = glm::dot( remaining, hit.normal );
      if ( inward < 0.0F ) remaining -= hit.normal * inward;
      blocked = true;
    }
    if ( !blocked ) break;
  }
  return { position.x, position.y };
}

auto Game::cut( float angle ) -> void
{
  const auto d = direction( angle );
  const auto end = m_player.xy() + d * ( .9F + m_sawLength );
  const auto start = m_player.xy() + d * .30F;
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
    if ( enemy.alive && distance( enemy.body.xy() ) < .60F )
    {
      enemy.alive = false;
      m_registry.erase( enemy.body.id() );
      m_scene.insert( id, { enemy.body.xy(), .05F }, { .95F, .95F, .1F },
                      UpdateMode::Static );
      enemy.body.snapshot();
      if ( m_lights.contains( id ) ) --m_enemyLights;
      m_lights.erase( enemy.body.id() );
      --m_remaining;
      m_effects.emit( ParticleType::Blood, { enemy.body.xy(), .9F }, 110 );
      m_effects.emit( ParticleType::Bone, { enemy.body.xy(), .85F }, 24 );
      m_bleeding.emplace_back( ParticleType::Blood, 90.0F, 1.1F,
                               glm::vec3{ enemy.body.xy(), .65F } );
    }
  }
  // Use one query for every prepared fragment, regardless of render asset
  // origin.
  const engine::CompoundCollider blade{
      .id = playerId,
      .position = { start, .80F },
      .shapes = { { .halfExtent = { .24F, .24F, .85F } } } };
  auto hits = engine::CollisionHandler::checkMovement( m_damageRegistry, blade,
                                                       { end, .80F } )
                  .contacts;
  const auto initial =
      engine::CollisionHandler::checkOverlap( m_damageRegistry, blade );
  hits.insert( hits.end(), initial.begin(), initial.end() );
  if ( hits.empty() ) return;
  std::set<engine::ObjectId> owners;
  for ( const auto& hit : hits ) owners.insert( hit.objectId );
  for ( const auto id : owners )
  {
    auto& object = m_breakables.at( m_damageOwners.at( id ) );
    bool changed = false;
    const auto destroy = [ & ]( std::size_t fragmentIndex ) -> void
    {
      if ( !object.body.destroyFragment( object.fragments.size(),
                                         fragmentIndex ) )
        return;
      const auto& fragment = object.fragments.at( fragmentIndex );
      changed = true;
      ++m_destroyed;
      if ( object.lamp )
      {
        --m_lamps;
        for ( const auto& child : object.body.attachments() )
          m_lights.erase( child.id() );
        object.body.clearAttachments();
      }
      const auto center = object.body.position() + fragment.collider.offset;
      if ( object.body.model() ) ++m_furnitureDestroyed;
      // A wall breach removes many small cells; scale the effect budget
      // accordingly, without changing furniture and lamp effects.
      m_effects.emit( ParticleType::Debris, center, object.wall ? 4 : 18,
                      fragment.material );
      m_effects.emit( ParticleType::Spark, center, object.wall ? 5 : 24 );
    };
    // Keep the index mapping stable until all contacts for this object are
    // consumed.
    std::size_t activeIndex = 0;
    for ( std::size_t fragmentIndex = 0;
          fragmentIndex < object.fragments.size(); ++fragmentIndex )
    {
      if ( !object.body.fragmentAlive( fragmentIndex ) ) continue;
      const auto& fragment = object.fragments.at( fragmentIndex );
      const auto index = activeIndex++;
      if ( object.wall )
      {
        const auto center = object.body.position() + fragment.collider.offset;
        const auto top = center.z + fragment.collider.halfExtent.z;
        if ( top > breachClearance + .001F ) continue;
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
          continue;
      }
      else if ( !std::ranges::any_of(
                    hits,
                    [ & ]( const engine::CollisionHit& hit ) -> bool
                    {
                      return hit.objectId == object.body.id() &&
                             hit.targetShape == index;
                    } ) )
        continue;
      destroy( fragmentIndex );
    }
    if ( changed )
    {
      // Simple support failure, not rigid-body physics. An inaccessible upper
      // part must not float forever once the cabinet carcass is gone.
      if ( object.dependentStart < object.fragments.size() &&
           !object.body.fragmentAlive( 0 ) )
        for ( std::size_t i = object.dependentStart;
              i < object.fragments.size(); ++i )
          destroy( i );
      rebuildCollider( object );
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
      if ( event.key == Key::B )
      {
        m_effects.emit( ParticleType::Spark, { m_player.xy(), .9F }, 5000 );
        m_effects.emit( ParticleType::Debris, { m_player.xy(), .6F }, 2000 );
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
  m_active = m_scene.updates(
      engine::IsoView{ { m_player.xy(), .6F }, m_engine->aspectRatio() } );
  m_player.snapshot();
  m_previousSawAngle = m_sawAngle;
  m_time += dt;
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
  if ( glm::dot( movement, movement ) > .01F )
  {
    // Fixed ISO camera: screen right is (+X,+Y), screen up is (-X,+Y).
    constexpr float axisScale = std::numbers::sqrt2_v<float> * .5F;
    movement =
        glm::normalize( glm::vec2{ ( movement.x - movement.y ) * axisScale,
                                   ( movement.x + movement.y ) * axisScale } );
    m_targetFacing = std::atan2( movement.y, movement.x );
    m_player.setRotation(
        { turn( m_player.yaw(), m_targetFacing, dt * 23.0F ), 0, 0 } );
    const auto step = movement * dt * 8.0F;
    m_player.setPosition( { moveActor( playerId, step ), 0 } );
    m_walk += dt * 19.0F;
  }
  else
  {
    m_walk = turn( m_walk, 0.0F, dt * 10.0F );
  }
  m_sawLength = std::clamp(
      m_sawLength + dt * 2.0F *
                        ( static_cast<float>( m_pressed.contains( Key::E ) ) -
                          static_cast<float>( m_pressed.contains( Key::Q ) ) ),
      .6F, 3.8F );
  const bool heldSaw = m_pressed.contains( Key::Space );
  m_deploy =
      std::clamp( m_deploy + dt * ( heldSaw ? 9.0F : -7.0F ), 0.0F, 1.0F );
  m_cutting = heldSaw && m_deploy > .85F;
  m_sawAngle = turn( m_sawAngle, m_player.yaw(), dt * 16.0F );
  m_sawHeight = std::lerp( .63F, .98F, m_deploy );
  const auto bob = std::sin( m_walk * 2.F ) * .035F;
  m_player.setPosition( { m_player.xy(), bob } );
  const auto relative = m_sawAngle - m_player.yaw();
  const auto blade =
      std::lerp( std::min( m_sawLength, .93F ), m_sawLength, m_deploy );
  const auto vibration = m_cutting ? std::sin( m_walk * 24.F ) * .012F : 0.F;
  if ( m_deploy < .05F )
    m_player.setChildPose( 0, { -.5F, 0, .70F }, { 0, -pi * .5F, 0 },
                           glm::vec3{ 1.17F } );
  else
    m_player.setChildPose(
        0, { direction( relative ) * .28F, m_sawHeight + vibration },
        { relative, 0, 0 }, { blade + .78F, 1.17F, 1.17F } );
  m_player.setChildPose( 1, { 0, 0, 2.F - bob }, {}, glm::vec3{ 1.F } );
  m_player.setChildPose(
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
    auto& enemy = m_enemies.at( id - enemyBase );
    enemy.body.snapshot();
    if ( !enemy.alive ) continue;
    const auto step =
        enemy.patrol * ( std::cos( m_time * .8F + enemy.phase ) * dt );
    if ( glm::dot( step, step ) > .000001F )
    {
      enemy.body.setRotation( { std::atan2( step.y, step.x ), 0, 0 } );
      enemy.body.setPosition( { moveActor( enemy.body.id(), step ), 0 } );
      m_scene.move( id, { enemy.body.xy(), .85F } );
    }
  }
  m_sawEmitter.setOffset( { 1.0F + m_sawLength, 0, m_sawHeight } );
  m_sawEmitter.setPose( { m_player.xy(), 0 }, m_sawAngle );
  if ( m_cutting ) m_sawEmitter.advance( m_effects, dt );
  const auto chimney = glm::vec3{ farmhouseCenter, 0 } + chimneyOffset;
  m_chimneyEmitter.setPose( chimney, 0.0F );
  if ( roofVisible( farmhouseCenter, m_player.xy() ) &&
       engine::IsoView{ { m_player.xy(), .6F }, m_engine->aspectRatio() }
           .overlaps( chimney, { 1, 1, 1 }, 10 ) )
    m_chimneyEmitter.advance( m_effects, dt );
  m_campfireSmoke.setPose( { campfirePosition, .62F }, 0.0F );
  if ( engine::IsoView{ { m_player.xy(), .6F }, m_engine->aspectRatio() }
           .overlaps( { campfirePosition, .62F }, { 1, 1, 1 }, 10 ) )
    m_campfireSmoke.advance( m_effects, dt );
  for ( auto& emitter : m_bleeding ) emitter.advance( m_effects, dt );
  std::erase_if( m_bleeding,
                 []( const ParticleEmitter& emitter ) -> bool
                 {
                   return emitter.expired();
                 } );
  m_effects.update( m_damageRegistry, dt );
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
    recordIsoState( m_player.xy().x, m_player.xy().y, m_destroyed,
                    static_cast<int>( m_effects.particleCount() ), m_sawLength,
                    m_attacks, m_remaining, static_cast<int>( m_cutting ) );
  }
}

auto Game::drawOwner( engine::RenderQueue& queue, engine::ObjectId id,
                      glm::vec2 camera ) const -> void
{
  if ( id >= enemyBase && id < enemyBase + m_enemies.size() )
  {
    drawEnemy( queue, m_enemies.at( id - enemyBase ) );
    return;
  }
  if ( const auto found = m_damageOwners.find( id );
       found != m_damageOwners.end() )
  {
    drawBreakable( queue, m_breakables.at( found->second ) );
    return;
  }
  if ( const auto tree = m_trees.find( id ); tree != m_trees.end() )
    submitHierarchy( queue, tree->second );
  else if ( const auto shrub = m_shrubs.find( id ); shrub != m_shrubs.end() )
    submitHierarchy( queue, shrub->second );
  else
  {
    const auto center = m_houses.at( id ).xy();
    box( queue, { center, -.015F }, { 12, 12, .03F }, { 0, 0, 0, 2 },
         { 1, 1, 1, 0 } );
    if ( roofVisible( center, camera ) )
    {
      // Trial two roof families on the existing house instances. Asset
      // selection remains explicit here until level authoring is designed.
      const bool woodenRoof = center.x < -20.0F || center.y > 20.0F;
      for ( const float side : { -1.0F, 1.0F } )
      {
        const auto roof = woodenRoof ? 39.0F : ( side > 0 ? 7.0F : 16.0F );
        box( queue, { center.x, center.y + side * 3.1F, 3.95F },
             { 12.7F, 6.65F, .20F }, { 0, 0, -side * .37F, roof },
             { 1, 1, 1, 0 } );
        box( queue, { center.x, center.y + side * 6.19F, 2.77F },
             { 12.8F, .19F, .23F }, { 0, 0, 0, 14 }, { .61F, .46F, .35F, 0 } );
      }
      box( queue, { center, 5.16F }, { 12.9F, .34F, .23F }, { 0, 0, 0, 14 },
           { .84F, .74F, .62F, 0 } );
      box( queue, { center.x + 3, center.y + 2, 4.81F }, { .88F, .90F, 2.5F },
           { 0, 0, 0, 38 }, { .94F, .91F, .87F, 0 } );
      box( queue, { center.x + 3, center.y + 2, 6.10F }, { 1.10F, 1.12F, .15F },
           { 0, 0, 0, 38 }, { .73F, .69F, .62F, 0 } );
      for ( const float x : { -6.0F, 6.0F } )
      {
        for ( int course = 0; course < 16; ++course )
        {
          const float fraction = ( static_cast<float>( course ) + .5F ) / 16.0F;
          box( queue, { center.x + x, center.y, wallHeight + fraction * 2.35F },
               { wallThickness, 12.0F * ( 1.0F - fraction ), 2.35F / 16.0F },
               { 0, 0, 0, 1 }, { 1, 1, 1, 0 } );
        }
      }
    }
  }
}

auto Game::drawEnemy( engine::RenderQueue& queue, const Enemy& enemy ) const
    -> void
{
  const auto alpha = queue.alpha();
  const auto ep = glm::vec2{ enemy.body.interpolatedPosition( alpha ) };
  if ( !enemy.alive )
  {
    shape( queue, engine::Mesh::Quad, { ep, .025F }, { 1.35F, 1.1F, 1.0F },
           { ep.x, 0, 0, 10 }, { 1, 1, 1, 0 } );
    return;
  }
  const auto d = direction( enemy.body.yaw( queue.alpha() ) );
  const glm::vec2 side{ -d.y, d.x };
  const auto sway = std::sin( m_time * 8.0F + ep.x ) * .18F;
  constexpr std::array<glm::vec4, 4> coats{ { { .55F, .47F, .36F, 0 },
                                              { .43F, .48F, .49F, 0 },
                                              { .55F, .39F, .31F, 0 },
                                              { .43F, .49F, .36F, 0 } } };
  const auto coat =
      coats.at( static_cast<std::size_t>( enemy.body.id() ) % coats.size() );
  modelPart( queue, Model::ActorTorso, { ep, .88F }, { .48F, .62F, .70F },
             { enemy.body.yaw( queue.alpha() ), 0, 0, 4 }, coat );
  modelPart(
      queue, Model::EnemyHead, { ep + d * .07F, 1.42F }, { .38F, .42F, .44F },
      { enemy.body.yaw( queue.alpha() ), 0, 0, 17 }, { .76F, .72F, .52F, 0 } );
  for ( const float sign : { -1.0F, 1.0F } )
  {
    modelPart( queue, Model::ActorLeg,
               { ep + side * ( sign * .18F ) + d * ( sign * sway ), .38F },
               { .23F, .24F, .68F },
               { enemy.body.yaw( queue.alpha() ), sign * sway, 0, 4 },
               { .51F, .45F, .40F, 0 } );
    modelPart( queue, Model::ActorForearm,
               { ep + side * ( sign * .34F ) + d * .17F, 1.04F },
               { .60F, .18F, .20F },
               { enemy.body.yaw( queue.alpha() ), -.15F, 0, 17 },
               { .68F, .63F, .46F, 0 } );
  }
}

auto Game::selectLights( engine::RenderQueue& queue, glm::vec2 p ) -> void
{
  const auto collect =
      [ this ]( const engine::GameObject& child, const glm::mat4& world ) -> void
  {
    if ( !child.light() ) return;
    auto color = child.light()->colorStrength;
    if ( child.id() == 2 && !m_cutting ) color.w = 0;
    m_lights.set( child.id(), glm::vec3{ world[ 3 ] }, child.light()->radius,
                  color );
  };
  m_enemyLights = 0;
  for ( std::size_t i = 0; i < enemyLightColors.size(); ++i )
  {
    const auto& enemy = m_enemies.at( i );
    if ( !enemy.alive ) continue;
    ++m_enemyLights;
    enemy.body.visit( glm::mat4{ 1.F }, queue.alpha(), collect );
  }
  m_player.visit( glm::mat4{ 1.F }, queue.alpha(), collect );
  const auto fireStrength = 3.9F + .45F * std::sin( m_time * 7.0F ) +
                            .25F * std::sin( m_time * 13.0F );
  m_lights.set( campfireLightId, { campfirePosition, .8F }, 5.0F,
                { 1.0F, .46F, .13F, fireStrength } );
  queue.setAmbient( { .20F, .23F, .29F } );
  m_selectedLights = m_lights.submit( queue, { p, .6F } );
}

auto Game::draw( engine::RenderQueue& queue ) -> void
{
  const auto alpha = queue.alpha();
  const auto p = glm::vec2{ m_player.interpolatedPosition( alpha ) };
  queue.setCamera( { p, 0.6F } );
  queue.setNormalMapping( m_normalMapping );
  box( queue, { 0, 0, -.13F }, { 208, 208, .24F }, { 0, 0, 0, 5 },
       { 1, 1, 1, 0 } );
  const engine::IsoView view{ queue.camera(), queue.aspectRatio() };
  const auto draws = m_scene.drawList( view );
  for ( const auto id : draws.visible ) drawOwner( queue, id, p );
  queue.setShadowOnly( true );
  for ( const auto id : draws.shadowOnly ) drawOwner( queue, id, p );
  queue.setShadowOnly( false );
  if ( view.overlaps( { campfirePosition, .5F }, { 1, 1, 1 } ) )
    drawCampfire( queue, campfirePosition, m_time );
  if ( m_surfaceDetails && view.overlaps( { 3, 0, 0 }, { 16, 12, 1 } ) )
    drawSurfaceDetails( queue );
  submitHierarchy( queue, m_player );
  const auto hiddenOwner =
      roofVisible( farmhouseCenter, p ) ? engine::ObjectId{} : farmhouseId;
  m_effects.draw( queue, m_damageRegistry, alpha, hiddenOwner );
  if ( m_showColliders )
  {
    const auto bounds = view.queryHalf();
    for ( const auto id : m_registry.candidates( view.center() - bounds,
                                                 view.center() + bounds ) )
    {
      const auto& object = m_registry.objects().at( id );
      for ( const auto& collider : object.shapes )
      {
        const auto center = object.position + collider.offset;
        const auto half = collider.halfExtent;
        const glm::vec4 color = id == m_contact
                                    ? glm::vec4{ 1, .25F, .1F, .9F }
                                    : glm::vec4{ .15F, 1, .25F, .65F };
        // Actual collider edges, not a second opaque model. Current debug
        // shapes use yaw only.
        const auto yaw = collider.rotation.x;
        const auto rotate = [ yaw ]( glm::vec3 local ) -> glm::vec3
        {
          return { local.x * std::cos( yaw ) - local.y * std::sin( yaw ),
                   local.x * std::sin( yaw ) + local.y * std::cos( yaw ),
                   local.z };
        };
        constexpr float thickness = .018F;
        for ( const float sign : { -1.0F, 1.0F } )
        {
          for ( const float side : { -1.0F, 1.0F } )
          {
            box( queue, center + rotate( { 0, side * half.y, sign * half.z } ),
                 { half.x * 2, thickness, thickness }, { yaw, 0, 0, 4 },
                 color );
            box( queue, center + rotate( { side * half.x, 0, sign * half.z } ),
                 { thickness, half.y * 2, thickness }, { yaw, 0, 0, 4 },
                 color );
            box( queue, center + rotate( { side * half.x, sign * half.y, 0 } ),
                 { thickness, thickness, half.z * 2 }, { yaw, 0, 0, 4 },
                 color );
          }
        }
      }
    }
  }
  selectLights( queue, p );
  recordWorldState( static_cast<int>( m_scene.size() ),
                    static_cast<int>( m_active.size() ),
                    static_cast<int>( draws.visible.size() ),
                    static_cast<int>( draws.shadowOnly.size() ), p.x, p.y );
}

auto Game::terminate() -> void
{
  m_pressed.clear();
  m_pressOrder.clear();
  m_engine = nullptr;
}
}  // namespace game
