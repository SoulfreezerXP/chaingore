#include "engine/collision_handler.h"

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

#include "engine/collidable.h"
#include "engine/collision_shape.h"
#include "engine/entity.h"
#include "engine/spatial_bounds.h"
#include "engine/spatial_grid.h"

namespace engine
{
  namespace
  {
    constexpr float epsilon = 1.0e-6F;

    struct Box
    {
      glm::vec3 m_center;
      glm::vec3 m_half;
      std::array< glm::vec3, 3 > m_axes;
    };

    auto orientation( glm::vec3 rotation ) -> glm::mat4
    {
      auto matrix = glm::rotate( glm::mat4{ 1.0F }, rotation.y,
                                 glm::vec3{ 0.0F, 1.0F, 0.0F } );
      matrix = glm::rotate( matrix, rotation.x, glm::vec3{ 1.0F, 0.0F, 0.0F } );
      return glm::rotate( matrix, rotation.z, glm::vec3{ 0.0F, 0.0F, 1.0F } );
    }

    auto makeBox( const Entity& entity, const CollisionShape& shape ) -> Box
    {
      const auto parent = orientation( entity.rotation() );
      const auto axes = parent * orientation( shape.m_rotation );
      return { .m_center = entity.position() +
                           glm::vec3{ parent * glm::vec4{ shape.m_offset, 0.0F } },
               .m_half = shape.m_halfExtent,
               .m_axes = { glm::vec3{ axes[ 0 ] }, glm::vec3{ axes[ 1 ] },
                           glm::vec3{ axes[ 2 ] } } };
    }

    auto extent( const Box& box ) -> glm::vec3
    {
      return glm::abs( box.m_axes[ 0 ] ) * box.m_half.x +
             glm::abs( box.m_axes[ 1 ] ) * box.m_half.y +
             glm::abs( box.m_axes[ 2 ] ) * box.m_half.z;
    }

    auto radius( const Box& box, glm::vec3 axis ) -> float
    {
      return std::abs( glm::dot( box.m_axes[ 0 ], axis ) ) * box.m_half.x +
             std::abs( glm::dot( box.m_axes[ 1 ], axis ) ) * box.m_half.y +
             std::abs( glm::dot( box.m_axes[ 2 ], axis ) ) * box.m_half.z;
    }

    auto separatingAxes( const Box& a, const Box& b )
        -> std::array< glm::vec3, 15 >
    {
      std::array< glm::vec3, 15 > axes{};
      std::ranges::copy( a.m_axes, axes.begin() );
      std::ranges::copy( b.m_axes, axes.begin() + 3 );
      auto index = axes.begin() + 6;
      for ( const auto& x : a.m_axes )
        for ( const auto& y : b.m_axes )
          *index++ = glm::cross( x, y );
      return axes;
    }

    // Continuous separating-axis test for two oriented boxes.
    // Intersect their time intervals on all 15 possible separating axes.
    auto sweep( const Box& a, const Box& b, glm::vec3 delta,
                EntityId id ) -> std::optional< CollisionHit >
    {
      float entry = -std::numeric_limits< float >::infinity();
      float exit = std::numeric_limits< float >::infinity();
      float depth = std::numeric_limits< float >::max();
      glm::vec3 normal{};
      glm::vec3 separation{};

      for ( auto axis : separatingAxes( a, b ) )
      {
        const auto length = glm::length( axis );
        if ( length < epsilon )
          continue;
        axis /= length;

        const auto d = glm::dot( a.m_center - b.m_center, axis );
        const auto v = glm::dot( delta, axis );
        const auto r = radius( a, axis ) + radius( b, axis );
        const auto penetration = r - std::abs( d );
        if ( penetration < depth )
        {
          depth = penetration;
          separation = d >= 0.0F ? axis : -axis;
        }

        if ( std::abs( v ) < epsilon )
        {
          if ( std::abs( d ) >= r - epsilon )
            return std::nullopt;
          continue;
        }

        const auto t1 = ( -r - d ) / v;
        const auto t2 = ( r - d ) / v;
        const auto first = std::min( t1, t2 );
        if ( first > entry )
        {
          entry = first;
          normal = v > 0.0F ? -axis : axis;
        }
        exit = std::min( exit, std::max( t1, t2 ) );
        if ( entry > exit )
          return std::nullopt;
      }

      if ( exit < 0.0F || entry > 1.0F )
        return std::nullopt;

      // Allow motion out of initial overlaps, and along resting contacts.
      if ( entry < 0.0F )
      {
        if ( glm::dot( delta, separation ) >= -epsilon )
          return std::nullopt;
        return CollisionHit{ .m_entityId = id, .m_fraction = 0.0F,
                             .m_normal = separation };
      }
      if ( glm::dot( delta, normal ) >= -epsilon )
        return std::nullopt;
      return CollisionHit{ .m_entityId = id, .m_fraction = entry,
                           .m_normal = normal };
    }
  }  // namespace

  CollisionHandler::CollisionHandler( const SpatialGrid& registry )
      : m_registry{ registry }
  {
  }

  auto CollisionHandler::bounds( const Entity& entity )
      -> std::optional< SpatialBounds >
  {
    const auto* collidable = dynamic_cast< const Collidable* >( &entity );
    if ( !collidable )
      return std::nullopt;

    std::optional< SpatialBounds > result;
    for ( const auto& shape : collidable->collisionShapes() )
    {
      const auto box = makeBox( entity, shape );
      const auto half = extent( box );
      const auto minimum = box.m_center - half;
      const auto maximum = box.m_center + half;
      if ( !result )
        result = SpatialBounds{ .m_minimum = minimum, .m_maximum = maximum };
      else
      {
        result->m_minimum = glm::min( result->m_minimum, minimum );
        result->m_maximum = glm::max( result->m_maximum, maximum );
      }
    }
    return result;
  }

  auto CollisionHandler::cast( const Entity& source,
                               glm::vec3 displacement ) const
      -> std::optional< CollisionHit >
  {
    const auto* movingCollider = dynamic_cast< const Collidable* >( &source );
    const auto sourceBounds = bounds( source );
    if ( !movingCollider || !sourceBounds || displacement == glm::vec3{} )
      return std::nullopt;

    const SpatialBounds area{
        .m_minimum = glm::min( sourceBounds->m_minimum,
                              sourceBounds->m_minimum + displacement ),
        .m_maximum = glm::max( sourceBounds->m_maximum,
                              sourceBounds->m_maximum + displacement ) };

    std::optional< CollisionHit > first;
    for ( const auto* candidate : m_registry.candidates( area ) )
    {
      if ( candidate == &source )
        continue;
      const auto* target = dynamic_cast< const Collidable* >( candidate );
      if ( !target )
        continue;

      for ( const auto& moving : movingCollider->collisionShapes() )
      {
        const auto a = makeBox( source, moving );
        for ( const auto& fixed : target->collisionShapes() )
        {
          const auto hit = sweep( a, makeBox( *candidate, fixed ),
                                  displacement, candidate->id() );
          if ( hit && ( !first || hit->m_fraction < first->m_fraction ) )
            first = hit;
        }
      }
    }
    return first;
  }
}  // namespace engine
