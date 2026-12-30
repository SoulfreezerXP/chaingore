#include "collision_handler.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "engine/game/collision_mesh.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "engine/game/surface_hit.h"
#include "engine/game/trigger.h"
#include "level_registry.h"
#include "trigger_queue.h"

namespace engine::game
{
  namespace
  {
    constexpr float distanceTolerance{ 1.0e-4F };
    constexpr float axisTolerance{ 1.0e-6F };
    constexpr int maxSweeps{ 4 };

    struct BoxContact
    {
      float m_fraction;
      bool m_blocks;
      glm::vec3 m_normal;
      bool m_initiallyOverlapping;
    };

    struct EntityContact
    {
      Entity* m_target;
      BoxContact m_contact;
    };

    // Sharing a registry cell does not imply overlapping maximum extents.
    auto overlapsRegion( const Entity& target, const LevelRegistry::SearchRegion& region ) -> bool
    {
      const auto other = LevelRegistry::maxRegion( target, target.position(), target.rotation() );
      return glm::all( glm::lessThanEqual( glm::abs( other.m_position - region.m_position ),
                                           .5F * ( region.m_dimensions + other.m_dimensions ) ) );
    }

    auto rotationMatrix( glm::vec3 rotation ) -> glm::mat4
    {
      auto matrix = glm::rotate( glm::mat4{ 1.0F }, rotation.y,
                                 glm::vec3{ 0.0F, 1.0F, 0.0F } );
      matrix = glm::rotate( matrix, rotation.x, glm::vec3{ 1.0F, 0.0F, 0.0F } );
      return glm::rotate( matrix, rotation.z, glm::vec3{ 0.0F, 0.0F, 1.0F } );
    }

    auto makeBox( glm::vec3 position, glm::vec3 rotation,
                  const CollisionShape& shape ) -> OrientedBox
    {
      const auto orientation = shape.m_rotateWithEntity
                                   ? rotationMatrix( rotation )
                                   : glm::mat4{ 1.0F };
      const auto local = orientation * rotationMatrix( shape.m_rotation );
      return OrientedBox{
          .m_center =
              position +
              glm::vec3{ orientation * glm::vec4{ shape.m_position, 0.0F } },
          .m_halfExtent = shape.m_dimensions * 0.5F,
          .m_axes = { glm::vec3{ local[ 0 ] }, glm::vec3{ local[ 1 ] },
                      glm::vec3{ local[ 2 ] } },
          .m_name = shape.m_name };
    }

    auto makeBox( const Entity& entity, const CollisionShape& shape )
        -> OrientedBox
    {
      return makeBox( entity.position(), entity.rotation(), shape );
    }

    auto projectionRadius( const OrientedBox& box, glm::vec3 axis ) -> float
    {
      return box.m_halfExtent.x * std::abs( glm::dot( axis, box.m_axes[ 0 ] ) ) +
             box.m_halfExtent.y * std::abs( glm::dot( axis, box.m_axes[ 1 ] ) ) +
             box.m_halfExtent.z * std::abs( glm::dot( axis, box.m_axes[ 2 ] ) );
    }

    // Intersect overlap time intervals on the 15 separating axes of two boxes.
    // This sweeps the entire displacement, without discrete movement steps.
    auto sweep( const OrientedBox& moving, const OrientedBox& obstacle,
                glm::vec3 displacement ) -> std::optional< BoxContact >
    {
      std::array< glm::vec3, 15 > axes{};
      auto next = std::ranges::copy( obstacle.m_axes, axes.begin() ).out;
      next = std::ranges::copy( moving.m_axes, next ).out;
      for ( const auto& a : obstacle.m_axes )
        for ( const auto& b : moving.m_axes )
          *next++ = glm::cross( a, b );

      auto first = -std::numeric_limits< float >::infinity();
      auto last = std::numeric_limits< float >::infinity();
      auto minimumDepth = std::numeric_limits< float >::infinity();
      glm::vec3 nearestNormal{ 0.0F };
      glm::vec3 entryNormal{ 0.0F };
      bool initiallyTouching{ true };
      bool tangentAxis{ false };
      bool leavingInitialSurface{ false };

      for ( auto axis : axes )
      {
        const auto length = glm::length( axis );
        if ( length <= axisTolerance )
          continue;

        axis /= length;
        const auto center = glm::dot( moving.m_center - obstacle.m_center, axis );
        const auto travel = glm::dot( displacement, axis );
        const auto radius = projectionRadius( moving, axis ) +
                            projectionRadius( obstacle, axis );
        const auto depth = radius - std::abs( center );
        const auto outward = center >= 0.0F ? axis : -axis;

        initiallyTouching = initiallyTouching && depth >= -distanceTolerance;
        if ( depth < minimumDepth )
        {
          minimumDepth = depth;
          nearestNormal = outward;
        }

        if ( depth <= distanceTolerance &&
             glm::dot( displacement, outward ) >= -axisTolerance )
          leavingInitialSurface = true;

        if ( std::abs( travel ) <= axisTolerance )
        {
          if ( depth < -distanceTolerance )
            return std::nullopt;
          if ( depth <= distanceTolerance )
            tangentAxis = true;
          continue;
        }

        const auto t0 = ( -radius - center ) / travel;
        const auto t1 = ( radius - center ) / travel;
        const auto entry = std::min( t0, t1 );
        if ( entry > first )
        {
          first = entry;
          // The last separating axis to overlap determines the contact normal.
          entryNormal = travel > 0.0F ? -axis : axis;
        }
        last = std::min( last, std::max( t0, t1 ) );
        if ( first > last )
          return std::nullopt;
      }

      if ( !initiallyTouching && ( last < 0.0F || first > 1.0F ) )
        return std::nullopt;

      // Touching surfaces permit tangential and departing movement.
      const bool blocks = !tangentAxis &&
          ( initiallyTouching
              ? !leavingInitialSurface &&
                    glm::dot( displacement, nearestNormal ) < -axisTolerance
              : last > first );

      return BoxContact{ .m_fraction = initiallyTouching ? 0.0F : std::clamp( first, 0.0F, 1.0F ),
                         .m_blocks = blocks,
                         .m_normal = initiallyTouching ? nearestNormal : entryNormal,
                         .m_initiallyOverlapping = minimumDepth > distanceTolerance };
    }

    auto removeInwardComponent( glm::vec3 vector, glm::vec3 normal ) -> glm::vec3
    {
      return vector - normal * std::min( glm::dot( vector, normal ), 0.0F );
    }
  }  // namespace

  auto Entity::orientedBox( std::size_t index ) const -> OrientedBox
  {
    return makeBox( *this, collisionMesh().at( index ) );
  }

  auto Entity::contactWith( const OrientedBox& source ) const
      -> std::optional< MeshContact >
  {
    // Use the movement solver's full oriented-box test, including edge axes.
    // Approximate a point for effects only after establishing actual overlap.
    const auto nearest = []( const OrientedBox& box, glm::vec3 p ) -> glm::vec3
    {
      auto point = box.m_center;
      for ( int k = 0; k < 3; ++k )
      {
        const auto axis = box.m_axes[ static_cast< std::size_t >( k ) ];
        const auto h = box.m_halfExtent[ k ];
        point += axis * glm::clamp( glm::dot( p - box.m_center, axis ), -h, h );
      }
      return point;
    };
    for ( const auto& shape : collisionMesh() )
    {
      const auto target = makeBox( *this, shape );
      if ( sweep( source, target, glm::vec3{} ) )
      {
        const auto point = nearest( source, target.m_center );
        return MeshContact{ .m_source = source.m_name,
                            .m_target = target.m_name,
                            .m_point = nearest( target, point ) };
      }
    }
    return std::nullopt;
  }

  auto Entity::contactWith( const Entity& source ) const
      -> std::optional< MeshContact >
  {
    for ( const auto& shape : source.collisionMesh() )
      if ( const auto hit = contactWith( makeBox( source, shape ) ) )
        return hit;
    return std::nullopt;
  }

  CollisionHandler::CollisionHandler( const LevelRegistry& levelRegistry,
                                      TriggerQueue& triggerQueue )
      : m_levelRegistry{ levelRegistry }, m_triggerQueue{ triggerQueue }
  {
  }

  auto CollisionHandler::traceSegment( glm::vec3 from, glm::vec3 to,
                                       const Entity* ignore ) const
      -> std::optional< SurfaceHit >
  {
    const auto delta = to - from;
    if ( delta == glm::vec3{} )
      return std::nullopt;

    std::optional< SurfaceHit > result;
    float closest = 1.F;
    const LevelRegistry::SearchRegion region{
        .m_position = from + .5F * delta,
        .m_dimensions = glm::abs( delta ) + 2.F * distanceTolerance };
    for ( const auto& entry : m_levelRegistry.query( region.m_position, region.m_dimensions ) )
    {
      if ( entry.m_entity == ignore )
        continue;
      const auto* body = entry.m_entity;
      if ( body->collisionMode() == Entity::CollisionMode::QueryOnly ||
           !overlapsRegion( *body, region ) )
        continue;
      for ( const auto& shape : body->collisionMesh() )
      {
        if ( !shape.m_blocking )
          continue;
        const auto box = makeBox( *entry.m_entity, shape );
        // Clip the segment against the three pairs of oriented box planes.
        float first = -1.F, last = closest;
        glm::vec3 normal{}, up{};
        for ( int i = 0; i < 3; ++i )
        {
          const auto axis = box.m_axes[ static_cast< std::size_t >( i ) ];
          const float p = glm::dot( from - box.m_center, axis );
          const float v = glm::dot( delta, axis );
          const float h = box.m_halfExtent[ i ];
          if ( std::abs( v ) <= axisTolerance )
          {
            if ( std::abs( p ) > h )
            {
              last = -1.F;
              break;
            }
            continue;
          }
          const float a = ( -h - p ) / v, b = ( h - p ) / v;
          if ( std::min( a, b ) > first )
          {
            first = std::min( a, b );
            normal = v > 0.F ? -axis : axis;
            up = i == 1 ? ( v > 0.F ? box.m_axes[ 2 ] : -box.m_axes[ 2 ] )
                        : box.m_axes[ 1 ];
          }
          last = std::min( last, std::max( a, b ) );
        }
        if ( first >= 0.F && first <= last && ( !result || first < closest ) )
        {
          closest = first;
          result = SurfaceHit{ .m_entity = entry.m_entity,
                               .m_point = from + first * delta,
                               .m_normal = normal,
                               .m_up = up,
                               .m_rotateWithEntity = shape.m_rotateWithEntity,
                               .m_receivesDecals = shape.m_receivesDecals };
        }
      }
    }
    return result;
  }

  auto CollisionHandler::checkCollisions(
      const Entity& entity, glm::vec3 position,
      glm::vec3 rotation, bool triggersOnly ) const -> std::vector< Collision >
  {
    std::vector< Collision > result;
    if ( entity.collisionMode() == Entity::CollisionMode::QueryOnly )
      return result;

    std::span< const CollisionShape > shapes;
    bool blockingOnly = false;
    const auto region = LevelRegistry::maxRegion( entity, position, rotation );
    for ( const auto& entry : m_levelRegistry.query( region.m_position, region.m_dimensions ) )
    {
      const auto* target = entry.m_entity;
      if ( target == &entity || target->collisionMode() == Entity::CollisionMode::QueryOnly ||
           !overlapsRegion( *target, region ) )
        continue;
      if ( shapes.empty() )
      {
        shapes = entity.collisionMesh();
        if ( shapes.empty() )
          return result;
        blockingOnly = triggersOnly && std::ranges::all_of( shapes, &CollisionShape::m_blocking );
      }
      const auto& other = target->collisionMesh();
      if ( other.empty() || ( blockingOnly &&
                             std::ranges::all_of( other, &CollisionShape::m_blocking ) ) )
        continue;

      Collision collision{ .m_entity = entry.m_entity, .m_blocking = false,
                           .m_nonBlocking = false };
      for ( const auto& a : shapes )
      {
        const auto box = makeBox( position, rotation, a );
        for ( const auto& b : other )
        {
          if ( triggersOnly && a.m_blocking && b.m_blocking )
            continue;
          // A zero-displacement SAT test detects actual volume intersections.
          const auto hit = sweep( box, makeBox( *entry.m_entity, b ), glm::vec3{ 0.0F } );
          if ( hit && hit->m_initiallyOverlapping )
          {
            if ( a.m_blocking && b.m_blocking )
              collision.m_blocking = true;
            else
              collision.m_nonBlocking = true;
          }
        }
      }
      if ( collision.m_blocking || collision.m_nonBlocking )
        result.push_back( collision );
    }
    return result;
  }

  auto CollisionHandler::updateCollisions( Entity& entity ) -> void
  {
    // A change to an empty or query-only mesh must still close old contacts.
    const auto collisions = checkCollisions( entity, entity.position(), entity.rotation(), true );

    // A previous partner may no longer be within the spatial query.
    std::erase_if( m_enterExitRelations, [&]( const auto& pair ) -> bool
    {
      const auto* partner = pair.first == &entity ? pair.second :
                            pair.second == &entity ? pair.first : nullptr;
      if ( !partner || std::ranges::any_of( collisions, [&]( const Collision& collision ) -> bool
           { return collision.m_entity == partner && collision.m_nonBlocking; } ) )
        return false;

      m_triggerQueue.push( *pair.first, *pair.second, TriggerType::Exit );
      m_triggerQueue.push( *pair.second, *pair.first, TriggerType::Exit );
      return true;
    } );

    for ( const auto& collision : collisions )
    {
      if ( !collision.m_nonBlocking )
        continue;

      auto* target = collision.m_entity;
      const auto pair = entity.id() < target->id() ? std::pair{ &entity, target } :
                                                    std::pair{ target, &entity };
      if ( std::ranges::find( m_enterExitRelations, pair ) == m_enterExitRelations.end() )
      {
        m_enterExitRelations.push_back( pair );
        m_triggerQueue.push( *pair.first, *pair.second, TriggerType::Enter );
        m_triggerQueue.push( *pair.second, *pair.first, TriggerType::Enter );
      }
    }
  }

  auto CollisionHandler::resolveMovement( Entity& entity,
                                           glm::vec3 targetPosition ) const -> MovementResult
  {
    auto position = entity.position();
    auto velocity = entity.velocity();
    auto remaining = targetPosition - position;
    if ( entity.collisionMode() == Entity::CollisionMode::QueryOnly )
      return MovementResult{ .m_position = targetPosition, .m_velocity = velocity };

    const auto region = LevelRegistry::maxRegion( entity, position, entity.rotation() );
    const auto offset = region.m_position - position;
    std::span< const CollisionShape > moving;

    // Each sweep covers the entire remaining path. After a blocking contact,
    // sweep the tangential remainder again to catch further walls and corners.
    for ( int pass = 0; pass < maxSweeps; ++pass )
    {
      if ( remaining == glm::vec3{ 0.0F } )
        break;

      const LevelRegistry::SearchRegion path{
          .m_position = position + offset + .5F * remaining,
          .m_dimensions = region.m_dimensions + glm::abs( remaining ) + 2.F * distanceTolerance };
      const auto candidates = m_levelRegistry.query( path.m_position, path.m_dimensions );

      float limit{ 1.0F };
      bool blocked{ false };
      std::vector< EntityContact > contacts;
      for ( const auto& entry : candidates )
      {
        auto& target = *entry.m_entity;
        if ( &target == &entity || target.collisionMode() == Entity::CollisionMode::QueryOnly ||
             !overlapsRegion( target, path ) )
          continue;

        if ( moving.empty() )
        {
          moving = entity.collisionMesh();
          if ( moving.empty() )
            return MovementResult{ .m_position = targetPosition, .m_velocity = velocity };
        }
        const auto& fixed = target.collisionMesh();
        if ( fixed.empty() )
          continue;
        for ( const auto& movingShape : moving )
        {
          if ( !movingShape.m_blocking )
            continue;

          auto box = makeBox( entity, movingShape );
          box.m_center += position - entity.position();
          for ( const auto& fixedShape : fixed )
            if ( const auto hit = fixedShape.m_blocking
                                      ? sweep( box, makeBox( target, fixedShape ), remaining )
                                      : std::nullopt )
            {
              contacts.push_back( EntityContact{ .m_target = &target, .m_contact = *hit } );
              if ( hit->m_blocks )
              {
                blocked = true;
                limit = std::min( limit, hit->m_fraction );
              }
            }
        }
      }

      // Order contacts within this sweep by entry time, then by entity ID.
      const auto tolerance = distanceTolerance /
          std::max( glm::length( remaining ), distanceTolerance );
      std::ranges::sort( contacts, []( const EntityContact& a, const EntityContact& b ) -> bool
      {
        if ( a.m_contact.m_fraction != b.m_contact.m_fraction )
          return a.m_contact.m_fraction < b.m_contact.m_fraction;
        return a.m_target->id() < b.m_target->id();
      } );

      position += remaining * limit;
      remaining *= 1.0F - limit;

      for ( const auto& contact : contacts )
      {
        if ( contact.m_contact.m_fraction > limit + tolerance )
          break;

        m_triggerQueue.push( entity, *contact.m_target, TriggerType::Contact );
        m_triggerQueue.push( *contact.m_target, entity, TriggerType::Contact );

        // Remove only the inward component at the first blocking contact(s).
        if ( contact.m_contact.m_blocks && contact.m_contact.m_fraction == limit )
        {
          auto normal = contact.m_contact.m_normal;
          if ( entity.collisionMode() == Entity::CollisionMode::Horizontal &&
               remaining.y == 0.F )
          {
            // Project the slide normal onto the ground plane to preserve height.
            normal.y = 0.F;
            const auto length = glm::length( normal );
            if ( length <= axisTolerance )
              continue;
            normal /= length;
          }
          remaining = removeInwardComponent( remaining, normal );
          velocity = removeInwardComponent( velocity, normal );
        }
      }

      if ( !blocked )
        break;
    }

    // Never apply an unchecked remainder if the sweep budget is exhausted.
    return MovementResult{ .m_position = position, .m_velocity = velocity };
  }
}  // namespace engine::game
