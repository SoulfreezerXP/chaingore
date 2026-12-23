#include "collision_handler.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <limits>
#include <optional>
#include <vector>

#include "engine/game/collidable.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "engine/game/trigger.h"
#include "level_registry.h"
#include "trigger_queue.h"

namespace engine::game
{
  namespace
  {
    constexpr float distanceTolerance{ 1.0e-4F };
    constexpr float axisTolerance{ 1.0e-6F };

    struct CollisionBox
    {
      glm::vec3 m_center;
      glm::vec3 m_halfExtent;
      std::array< glm::vec3, 3 > m_axes;
    };

    struct BoxContact
    {
      float m_fraction;
      bool m_blocks;
    };

    struct EntityContact
    {
      Entity* m_target;
      float m_fraction;
    };

    auto rotationMatrix( glm::vec3 rotation ) -> glm::mat4
    {
      auto matrix = glm::rotate( glm::mat4{ 1.0F }, rotation.y,
                                 glm::vec3{ 0.0F, 1.0F, 0.0F } );
      matrix = glm::rotate( matrix, rotation.x, glm::vec3{ 1.0F, 0.0F, 0.0F } );
      return glm::rotate( matrix, rotation.z, glm::vec3{ 0.0F, 0.0F, 1.0F } );
    }

    auto makeBox( const Entity& entity, const CollisionShape& shape ) -> CollisionBox
    {
      const auto orientation = rotationMatrix( entity.rotation() );
      const auto local = orientation * rotationMatrix( shape.m_rotation );
      return CollisionBox{
          .m_center = entity.position() +
                      glm::vec3{ orientation * glm::vec4{ shape.m_position, 0.0F } },
          .m_halfExtent = shape.m_dimensions * 0.5F,
          .m_axes = { glm::vec3{ local[ 0 ] }, glm::vec3{ local[ 1 ] },
                      glm::vec3{ local[ 2 ] } } };
    }

    auto worldHalfExtent( const CollisionBox& box ) -> glm::vec3
    {
      return glm::abs( box.m_axes[ 0 ] ) * box.m_halfExtent.x +
             glm::abs( box.m_axes[ 1 ] ) * box.m_halfExtent.y +
             glm::abs( box.m_axes[ 2 ] ) * box.m_halfExtent.z;
    }

    auto projectionRadius( const CollisionBox& box, glm::vec3 axis ) -> float
    {
      return box.m_halfExtent.x * std::abs( glm::dot( axis, box.m_axes[ 0 ] ) ) +
             box.m_halfExtent.y * std::abs( glm::dot( axis, box.m_axes[ 1 ] ) ) +
             box.m_halfExtent.z * std::abs( glm::dot( axis, box.m_axes[ 2 ] ) );
    }

    // Intersect overlap time intervals on the 15 separating axes of two boxes.
    // This sweeps the entire displacement, without discrete movement steps.
    auto sweep( const CollisionBox& moving, const CollisionBox& obstacle,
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
        first = std::max( first, std::min( t0, t1 ) );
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
                         .m_blocks = blocks };
    }
  }  // namespace

  auto CollisionHandler::collisionExtent( const Entity& entity,
                                           const Collidable& collidable ) -> glm::vec3
  {
    glm::vec3 extent{ 0.0F };
    for ( const auto& shape : collidable.collisionShapes() )
    {
      const auto box = makeBox( entity, shape );
      extent = glm::max( extent, glm::abs( box.m_center - entity.position() ) +
                                 worldHalfExtent( box ) );
    }
    return extent;
  }

  auto CollisionHandler::resolveMovement( const LevelRegistry& registry,
                                           TriggerQueue& triggers, Entity& entity,
                                           const Collidable& source,
                                           glm::vec3 targetPosition ) -> MovementResult
  {
    if ( source.collisionShapes().empty() )
      return MovementResult{ .m_position = targetPosition, .m_blocked = false };

    const auto displacement = targetPosition - entity.position();

    // Broad phase: one centred box enclosing the complete movement path.
    const auto extent = collisionExtent( entity, source );
    const auto candidates = registry.query(
        entity.position() + displacement * 0.5F,
        extent * 2.0F + glm::abs( displacement ) + glm::vec3{ 2.0F * distanceTolerance } );

    // Narrow phase: continuous oriented-box sweep against each candidate.
    float limit{ 1.0F };
    bool blocked{ false };
    std::vector< EntityContact > contacts;
    for ( const auto& entry : candidates )
    {
      auto& target = *entry.m_entity;
      if ( &target == &entity )
        continue;

      const auto* obstacle = dynamic_cast< const Collidable* >( &target );
      if ( !obstacle || obstacle->collisionShapes().empty() )
        continue;

      for ( const auto& movingShape : source.collisionShapes() )
      {
        const auto box = makeBox( entity, movingShape );
        for ( const auto& fixedShape : obstacle->collisionShapes() )
          if ( const auto hit = sweep( box, makeBox( target, fixedShape ), displacement ) )
          {
            contacts.push_back( EntityContact{ .m_target = &target, .m_fraction = hit->m_fraction } );
            if ( hit->m_blocks )
            {
              blocked = true;
              limit = std::min( limit, hit->m_fraction );
            }
          }
      }
    }

    // Only contacts actually reached on the allowed path are delivered.
    // Deliver in contact-time order, with entity ID breaking ties.
    const auto tolerance = distanceTolerance /
        std::max( glm::length( displacement ), distanceTolerance );
    std::ranges::sort( contacts, []( const EntityContact& a, const EntityContact& b ) -> bool
    {
      if ( a.m_fraction != b.m_fraction )
        return a.m_fraction < b.m_fraction;
      return a.m_target->id() < b.m_target->id();
    } );

    for ( const auto& contact : contacts )
      if ( contact.m_fraction <= limit + tolerance )
      {
        triggers.push( entity, *contact.m_target, TriggerType::Contact );
        triggers.push( *contact.m_target, entity, TriggerType::Contact );
      }

    return MovementResult{
        .m_position = limit == 1.0F ? targetPosition : entity.position() + displacement * limit,
        .m_blocked = blocked };
  }
}  // namespace engine::game
