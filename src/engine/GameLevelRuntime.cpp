#include "GameLevelRuntime.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/ObjectId.h"
#include "engine/Engine.h"
#include "engine/GameLevel.h"
#include "engine/GameObject.h"
#include "engine/Camera3D.h"
#include "engine/Model3D.h"
#include "engine/SpatialGrid.h"
#include "engine/RenderQueue.h"

namespace engine
{
GameLevelRuntime::GameLevelRuntime( std::shared_ptr<GameLevel> level )
    : m_level( std::move( level ) ), m_collision( *m_level, m_registry ), m_scene( m_registry )
{
  m_level->m_runtime = this;
  for ( const auto& item : m_level->m_objects ) add( *item.second );
}

GameLevelRuntime::~GameLevelRuntime()
{
  // Disarm all non-owning notification links before releasing the level.
  for ( auto& item : m_entries )
  {
    item.second.changes->pending = nullptr;
    item.second.changes->root = nullptr;
  }
  // Descendants share the disarmed record. They can safely retain it until
  // rebinding or destruction; no traversal allocation is needed in teardown.
  for ( const auto& item : m_level->m_objects ) item.second->m_change.reset();
  m_level->m_runtime = nullptr;
}

auto GameLevelRuntime::add( GameObject& object ) -> void
{
  auto changes = std::make_shared<GameObject::ChangeState>();
  changes->root = &object;
  changes->pending = &m_pending;
  changes->flags = static_cast<unsigned>( GameObject::Change::Structure );
  auto& entry = m_entries.try_emplace( object.id() ).first->second;
  entry.changes = std::move( changes );
  object.bindChanges( entry.changes );
  m_pending.push_back( object.id() );
}

auto GameLevelRuntime::clearLights( Entry& entry ) -> void
{
  for ( const auto id : entry.lights ) m_lights.erase( id );
  entry.lights.clear();
}

auto GameLevelRuntime::remove( GameObject& object ) -> void
{
  const auto id = object.id();
  auto found = m_entries.find( id );
  if ( found != m_entries.end() )
  {
    found->second.changes->pending = nullptr;
    found->second.changes->root = nullptr;
    object.bindChanges( {} );
    clearLights( found->second );
    m_entries.erase( found );
  }
  std::erase( m_pending, id );
  m_lightOwners.erase( id );
  m_registry.erase( id );
  m_scene.erase( id );
}

auto GameLevelRuntime::registerBounds( Entry& entry, const GameObject& object ) -> void
{
  SpatialBounds area{ .minimum = object.position(), .maximum = object.position() };
  const auto include = [ & ]( SpatialBounds bounds ) -> void
  {
    area.minimum = glm::min( area.minimum, bounds.minimum );
    area.maximum = glm::max( area.maximum, bounds.maximum );
  };
  if ( const auto* visual = m_scene.find( object.id() ) ) include( *visual );
  entry.childColliders = false;
  if ( object.collisionEnabled() )
  {
    const auto colliders = object.worldColliders();
    if ( colliders )
    {
      for ( const auto& collider : *colliders )
      {
        entry.childColliders = entry.childColliders || collider.id != object.id();
        include( CollisionHandler::bounds( collider ) );
      }
    }
    else
      std::cerr << "Unsupported skewed or singular collider " << object.id() << '\n';
  }
  if ( const auto damage = object.damageCollider(); damage && !damage->shapes.empty() )
    include( CollisionHandler::bounds( *damage ) );
  m_registry.set( object.id(), area );
}

auto GameLevelRuntime::syncVisual( const GameObject& object ) -> void
{
  if ( !object.m_sceneVisible )
  {
    m_scene.erase( object.id() );
    return;
  }
  if ( object.m_visualBounds && !object.m_visualBounds->includeHierarchy )
  {
    const auto& bounds = *object.m_visualBounds;
    m_scene.insert( object.id(), object.position() + bounds.center, bounds.extent,
                    object.m_updateMode );
    return;
  }
  const auto bounds = object.m_visualBounds.value_or( VisualBounds{} );
  m_scene.sync( object, bounds.center, bounds.extent, object.m_updateMode );
}

auto GameLevelRuntime::syncLights( const GameObject& object, float alpha ) -> void
{
  // Membership changes are handled in sync(); the interpolated light pose is
  // resolved only for light-bearing roots, never by scanning all level objects.
  object.visit( glm::mat4{ 1.F }, alpha,
      [ & ]( const GameObject& node, const glm::mat4& world ) -> void
      {
        const auto& light = node.light();
        if ( !light ) return;
        m_lights.set( node.id(), glm::vec3{ world[ 3 ] }, light->radius, light->colorStrength );
      } );
}

auto GameLevelRuntime::sync( Entry& entry, GameObject& object, unsigned flags ) -> void
{
  const auto changed = [ flags ]( GameObject::Change kind ) -> bool
  {
    return ( flags & static_cast<unsigned>( kind ) ) != 0U;
  };
  const bool structure = !entry.initialized || changed( GameObject::Change::Structure );
  const bool rootPose = changed( GameObject::Change::RootPose );
  const bool childPose = changed( GameObject::Change::ChildPose );
  const auto delta = object.position() - entry.position;
  const bool fixedBounds = object.m_visualBounds && !object.m_visualBounds->includeHierarchy;
  const bool visualChanged = structure || ( !fixedBounds && ( rootPose || childPose ) );
  if ( visualChanged ) syncVisual( object );
  else if ( delta != glm::vec3{} ) m_scene.translate( object.id(), delta );

  if ( visualChanged || rootPose || ( childPose && entry.childColliders ) )
    registerBounds( entry, object );
  else if ( delta != glm::vec3{} )
    m_registry.translate( object.id(), delta );

  if ( structure )
  {
    clearLights( entry );
    if ( object.m_lightsEnabled )
      object.visit( glm::mat4{ 1.F }, 1.F,
          [ & ]( const GameObject& node, const glm::mat4& ) -> void
          {
            if ( node.light() ) entry.lights.push_back( node.id() );
          } );
    if ( entry.lights.empty() ) m_lightOwners.erase( object.id() );
    else m_lightOwners.insert( object.id() );
  }
  if ( !entry.lights.empty() )
  {
    entry.dynamicLights = object.m_snapshot;
    if ( !entry.dynamicLights ) syncLights( object, 1.F );
  }
  entry.position = object.position();
  entry.initialized = true;
}

auto GameLevelRuntime::flushChanges() -> void
{
  for ( const auto id : m_pending )
  {
    auto& entry = m_entries.at( id );
    const auto flags = std::exchange( entry.changes->flags, 0U );
    if ( flags != 0U ) sync( entry, *entry.changes->root, flags );
  }
  m_pending.clear();
}

auto GameLevelRuntime::moveObject( GameObject& object, glm::vec3 displacement ) -> Engine::MovementResult
{
  flushChanges();
  if ( object.m_level != m_level.get() ) return {};
  const auto id = object.id();
  auto position = object.position();
  auto source = m_collision.find( id, CollisionQuery::Movement );
  if ( !source )
  {
    object.setPosition( position + displacement );
    flushChanges();
    return {};
  }
  auto remaining = displacement;
  Engine::MovementResult movement;
  for ( int iteration = 0; iteration < 3; ++iteration )
  {
    if ( glm::dot( remaining, remaining ) < 1.e-10F ) break;
    const auto target = position + remaining;
    const auto result = m_collision.checkMovement( *source, target, CollisionQuery::Movement );
    movement.shapeTests += result.shapeTests;
    position = result.allowedPosition;
    source->position = position;
    if ( !result.contacts.empty() ) movement.contact = result.contacts.front().objectId;
    remaining = target - position;
    bool blocked = false;
    for ( const auto& hit : result.contacts )
    {
      if ( hit.type != CollisionType::Blocking ) continue;
      const auto inward = glm::dot( remaining, hit.normal );
      if ( inward < 0.F ) remaining -= hit.normal * inward;
      blocked = true;
    }
    if ( !blocked ) break;
  }
  object.setPosition( position );
  flushChanges();
  return movement;
}

auto GameLevelRuntime::findFreePosition( GameObject& object, glm::vec3 step, int attempts ) -> bool
{
  flushChanges();
  if ( object.m_level != m_level.get() ) return false;
  auto collider = object.collisionInWorld( object.localTransform() );
  if ( !collider ) return false;
  for ( int attempt = 0; attempt < attempts; ++attempt )
  {
    if ( m_collision.checkOverlap( *collider, CollisionQuery::Movement ).empty() ) break;
    collider->position += step;
  }
  object.setPosition( collider->position );
  return true;
}

auto GameLevelRuntime::damageSurfaces() -> CollisionView
{
  flushChanges();
  return CollisionView{ m_collision, CollisionQuery::Damage };
}

auto GameLevelRuntime::activeObjects( const Camera3D& camera, float aspect ) -> std::vector<ObjectId>
{
  flushChanges();
  return m_scene.updates( CameraView{ camera, aspect } );
}

auto GameLevelRuntime::submitLevel( RenderQueue& queue,
                                const std::function<void( const GameObject& )>& submit )
    -> Engine::SceneCounts
{
  flushChanges();
  const auto draws = m_scene.drawList( CameraView{ queue.camera(), queue.aspectRatio() } );
  for ( const auto id : draws.visible ) submit( m_level->object( id ) );
  queue.setShadowOnly( true );
  for ( const auto id : draws.shadowOnly ) submit( m_level->object( id ) );
  queue.setShadowOnly( false );
  return { .total = m_scene.size(), .visible = draws.visible.size(),
           .shadowOnly = draws.shadowOnly.size() };
}

auto GameLevelRuntime::submitLights( RenderQueue& queue ) -> std::size_t
{
  flushChanges();
  for ( const auto id : m_lightOwners )
  {
    const auto& entry = m_entries.at( id );
    if ( entry.dynamicLights ) syncLights( *entry.changes->root, queue.alpha() );
  }
  queue.setAmbient( m_level->ambientLight() );
  return m_lights.submit( queue );
}

auto GameLevelRuntime::submitCollisionDebug( RenderQueue& queue, ObjectId contact, MaterialID material ) -> void
{
  flushChanges();
  const CameraView view{ queue.camera(), queue.aspectRatio() };
  const auto edge = [ &queue ]( glm::vec3 position, glm::vec3 scale,
                                glm::vec3 rotation, MaterialID surface, glm::vec4 color ) -> void
  {
    queue.add( Mesh::Box, { .position = position, .scale = scale,
                            .rotation = rotation, .material = surface, .color = color } );
  };
    const auto bounds = view.queryHalf();
    for ( const auto root : m_registry.candidates( view.center() - bounds,
                                                 view.center() + bounds ) )
    {
      for ( const auto& object : m_collision.colliders( root, CollisionQuery::Movement ) )
      {
      const auto id = object.id;
      for ( const auto& collider : object.shapes )
      {
        const auto center = object.position + collider.offset;
        const auto half = collider.halfExtent;
        const glm::vec4 color = id == contact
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
            edge( center + rotate( { 0, side * half.y, sign * half.z } ),
                 { half.x * 2, thickness, thickness }, { yaw, 0, 0 }, material,
                 color );
            edge( center + rotate( { side * half.x, 0, sign * half.z } ),
                 { thickness, half.y * 2, thickness }, { yaw, 0, 0 }, material,
                 color );
            edge( center + rotate( { side * half.x, sign * half.y, 0 } ),
                 { thickness, thickness, half.z * 2 }, { yaw, 0, 0 }, material,
                 color );
          }
        }
      }
      }
    }

}
}  // namespace engine
