#include "box_sweep.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <limits>
#include <optional>

#include "engine/game/render_state.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>

#include "engine/game/collision_mesh.h"

namespace engine::game
{
  namespace
  {
    constexpr float tolerance = 1.0e-5F;

    auto orientation( glm::vec3 angles ) -> glm::quat
    {
      if ( angles == glm::vec3{ 0.F } )
        return { 1.F, 0.F, 0.F, 0.F };
      return glm::quat_cast(
          glm::eulerAngleYXZ( angles.y, angles.x, angles.z ) );
    }

    auto angleBetween( glm::quat a, glm::quat b ) -> float
    {
      if ( a == b )
        return 0.F;
      return 2.F * std::acos( std::min( 1.F, std::abs( glm::dot( a, b ) ) ) );
    }

    auto radius( const OrientedBox& box, glm::vec3 axis ) -> float
    {
      return box.m_halfExtent.x *
                 std::abs( glm::dot( axis, box.m_axes[ 0 ] ) ) +
             box.m_halfExtent.y *
                 std::abs( glm::dot( axis, box.m_axes[ 1 ] ) ) +
             box.m_halfExtent.z * std::abs( glm::dot( axis, box.m_axes[ 2 ] ) );
    }

    auto nearest( const OrientedBox& box, glm::vec3 point ) -> glm::vec3
    {
      auto result = box.m_center;
      for ( int i = 0; i < 3; ++i )
      {
        const auto axis = box.m_axes[ static_cast< std::size_t >( i ) ];
        const auto half = box.m_halfExtent[ i ];
        result += axis * glm::clamp( glm::dot( point - box.m_center, axis ),
                                     -half, half );
      }
      return result;
    }
  }  // namespace

  auto steps( const BoxPath& path ) -> int
  {
    auto turn =
        path.m_end.m_rotateWithEntity
            ? angleBetween( path.m_from.m_rotation, path.m_to.m_rotation )
            : 0.F;
    if ( !path.m_path.empty() )
    {
      turn = 0.F;
      for ( const auto& step : path.m_path )
        turn += angleBetween( step.m_from.m_rotation, step.m_to.m_rotation );
    }
    const auto bend =
        path.m_start.m_rotation == path.m_end.m_rotation
            ? 0.F
            : angleBetween( orientation( path.m_start.m_rotation ),
                            orientation( path.m_end.m_rotation ) );
    // Translation needs one continuous test. Approximate arcs in intervals
    // of at most five degrees, even when both endpoint boxes miss.
    return std::max( 1, static_cast< int >( std::ceil(
                            ( turn + bend ) / glm::radians( 5.F ) ) ) );
  }

  auto boxAt( const BoxPath& path, float time, glm::vec3 position )
      -> OrientedBox
  {
    glm::quat world{ 1.F, 0.F, 0.F, 0.F };
    glm::vec3 scale, pivot;
    if ( path.m_path.empty() )
    {
      if ( path.m_end.m_rotateWithEntity )
        world = path.m_from.m_rotation == path.m_to.m_rotation
                    ? path.m_to.m_rotation
                    : glm::slerp( path.m_from.m_rotation, path.m_to.m_rotation,
                                  time );
      scale = glm::mix( path.m_from.m_scale, path.m_to.m_scale, time );
      pivot = glm::mix( path.m_from.m_pivot, path.m_to.m_pivot, time );
    }
    else
    {
      const auto pose = samplePath( path.m_path, time, position );
      if ( path.m_end.m_rotateWithEntity )
        world = pose.m_rotation;
      scale = pose.m_scale;
      pivot = pose.m_pivot;
      position = pose.m_position;
    }
    const auto offset =
        glm::mix( path.m_start.m_position, path.m_end.m_position, time ) -
        pivot;
    auto local = orientation( path.m_start.m_rotation );
    if ( path.m_start.m_rotation != path.m_end.m_rotation )
      local = glm::slerp( local, orientation( path.m_end.m_rotation ), time );
    const auto axes = glm::mat3_cast( world * local );
    auto half = .5F * glm::mix( path.m_start.m_dimensions,
                                path.m_end.m_dimensions, time );
    // Enclose a scaled, locally rotated box in its rigid axes.
    if ( scale != glm::vec3{ 1.F } )
    {
      const auto basis = glm::mat3_cast( local );
      const auto edges = glm::transpose( basis ) *
                         glm::mat3{ scale * basis[ 0 ], scale * basis[ 1 ],
                                    scale * basis[ 2 ] };
      half = glm::abs( edges[ 0 ] ) * half.x + glm::abs( edges[ 1 ] ) * half.y +
             glm::abs( edges[ 2 ] ) * half.z;
    }
    return { .m_center = position + world * ( scale * offset ),
             .m_halfExtent = half,
             .m_axes = { axes[ 0 ], axes[ 1 ], axes[ 2 ] } };
  }

  namespace
  {
    using Axes = std::array< glm::vec3, 15 >;

    auto separatingAxes( const OrientedBox& a, const OrientedBox& b ) -> Axes
    {
      Axes axes{};
      auto next = std::ranges::copy( a.m_axes, axes.begin() ).out;
      next = std::ranges::copy( b.m_axes, next ).out;
      for ( const auto& x : a.m_axes )
        for ( const auto& y : b.m_axes ) *next++ = glm::cross( x, y );
      return axes;
    }

    auto contactPoint( const OrientedBox& a, const OrientedBox& b ) -> glm::vec3
    {
      const auto point = nearest( a, nearest( b, a.m_center ) );
      return .5F * ( point + nearest( b, point ) );
    }

    // On a monotone interval the gap falls from a positive value to zero.
    // Use the stable root of gap + (end - gap - q)*t + q*t².
    auto crossing( float gap, float end, float q ) -> float
    {
      if ( end >= 0.F )
        return 1.F;
      if ( q == 0.F )
        return gap / ( gap - end );
      const double slope = static_cast< double >( gap ) -
                           static_cast< double >( end ) +
                           static_cast< double >( q );
      const double discriminant =
          slope * slope -
          4.0 * static_cast< double >( q ) * static_cast< double >( gap );
      return static_cast< float >(
          2.0 * static_cast< double >( gap ) /
          ( slope + std::sqrt( std::max( 0.0, discriminant ) ) ) );
    }

    struct Contact
    {
      float m_time;
      glm::vec3 m_normal;
      std::size_t m_axis;
      bool m_tangent;
    };

    auto interval( const Axes& axes, const OrientedBox& a,
                   const OrientedBox& endA, const OrientedBox& b,
                   const OrientedBox& endB, glm::vec3 curve, float from,
                   float to ) -> std::optional< Contact >
    {
      float first = 0.F;
      float last = 1.F;
      float closest = -std::numeric_limits< float >::infinity();
      glm::vec3 normal{};
      std::size_t contactAxis{};
      bool tangent = false;
      bool departing = false;
      for ( std::size_t i = 0; i < axes.size(); ++i )
      {
        auto axis = axes[ i ];
        const float length = glm::length( axis );
        if ( length < 1.e-6F )
          continue;
        axis /= length;
        const float start = glm::dot( a.m_center - b.m_center, axis );
        const float end = glm::dot( endA.m_center - endB.m_center, axis );
        const float r0 = radius( a, axis ) + radius( b, axis );
        const float r1 = radius( endA, axis ) + radius( endB, axis );
        for ( const float sign : { -1.F, 1.F } )
        {
          const float g0 = sign * start - r0;
          const float g1 = sign * end - r1;
          const float q = sign * glm::dot( curve, axis );
          const float gap = from == 0.F ? g0
                                        : glm::mix( g0, g1, from ) +
                                              q * from * ( from - 1.F );
          const float finalGap =
              to == 1.F ? g1 : glm::mix( g0, g1, to ) + q * to * ( to - 1.F );
          const float coefficient = q * ( to - from ) * ( to - from );
          if ( gap > tolerance && finalGap > tolerance )
            return std::nullopt;
          if ( first == 0.F && gap > closest )
          {
            closest = gap;
            normal = axis * sign;
            contactAxis = i;
          }
          if ( gap > tolerance )
          {
            const float enter = crossing( gap, finalGap, coefficient );
            if ( enter > first )
            {
              first = enter;
              normal = axis * sign;
              contactAxis = i;
            }
          }
          else if ( finalGap > tolerance )
            last =
                std::min( last, 1.F - crossing( finalGap, gap, coefficient ) );

          if ( gap >= -tolerance )
          {
            // Equal gaps on a tiny interval near a turn do not imply
            // sliding. The gap must be constant along the whole path.
            tangent |= std::abs( g1 - g0 ) <= 1.e-6F && std::abs( q ) <= 1.e-6F;
            departing |= finalGap > gap + 1.e-6F;
          }
          if ( first > last )
            return std::nullopt;
        }
      }
      if ( first == 0.F && departing )
        return std::nullopt;

      return Contact{ .m_time = from + first * ( to - from ),
                      .m_normal = normal,
                      .m_axis = contactAxis,
                      .m_tangent = tangent };
    }
  }  // namespace

  auto surfaceGap( const OrientedBox& a, const OrientedBox& b,
                   glm::vec3 normal ) -> float
  {
    return glm::dot( a.m_center - b.m_center, normal ) -
           ( radius( a, normal ) + radius( b, normal ) );
  }

  auto overlap( const OrientedBox& a, const OrientedBox& b, bool horizontal )
      -> std::optional< BoxOverlap >
  {
    float depth = std::numeric_limits< float >::infinity();
    glm::vec3 normal{};
    float horizontalDepth = depth;
    glm::vec3 horizontalAxis{};
    for ( auto axis : separatingAxes( a, b ) )
    {
      const float length = glm::length( axis );
      if ( length < 1.e-6F )
        continue;
      axis /= length;
      const float offset = glm::dot( a.m_center - b.m_center, axis );
      const float distance =
          radius( a, axis ) + radius( b, axis ) - std::abs( offset );
      if ( distance <= tolerance )
        return std::nullopt;
      if ( distance < depth )
      {
        depth = distance;
        normal = offset < 0.F ? -axis : axis;
      }
      if ( horizontal )
      {
        // Moving one metre along the projected axis closes only its
        // horizontal component of the gap. Minimize that constrained travel.
        axis.y = 0.F;
        const float reach = glm::length( axis );
        if ( reach > 1.e-6F && distance / reach < horizontalDepth )
        {
          horizontalDepth = distance / reach;
          horizontalAxis = ( offset < 0.F ? -axis : axis ) / reach;
        }
      }
    }
    return BoxOverlap{ .m_normal = normal,
                       .m_separationAxis = horizontal ? horizontalAxis : normal,
                       .m_depth = horizontal ? horizontalDepth : depth,
                       .m_point = contactPoint( a, b ) };
  }

  auto sweep( const OrientedBox& a, const OrientedBox& endA,
              const OrientedBox& b, const OrientedBox& endB,
              glm::vec3 quadraticA, glm::vec3 quadraticB )
      -> std::optional< BoxHit >
  {
    const auto axes = separatingAxes( a, b );
    const auto travel =
        ( endA.m_center - a.m_center ) - ( endB.m_center - b.m_center );
    const auto curve = quadraticA - quadraticB;
    // A projected gap can turn once per face. Split only at those turns so
    // we also catch a complete pass through a box between two clear endpoints.
    std::array< float, 31 > ends{};
    std::size_t count{};
    if ( curve != glm::vec3{ 0.F } )
    {
      for ( const auto& axis : axes )
      {
        const float q = glm::dot( curve, axis );
        if ( q == 0.F )
          continue;
        const float shift = glm::dot( travel, axis );
        const float growth = radius( endA, axis ) + radius( endB, axis ) -
                             ( radius( a, axis ) + radius( b, axis ) );
        for ( const float sign : { -1.F, 1.F } )
        {
          const float turn = .5F - ( shift - sign * growth ) / ( 2.F * q );
          if ( turn > 0.F && turn < 1.F )
            ends[ count++ ] = turn;
        }
      }
      std::sort( ends.begin(),
                 ends.begin() + static_cast< std::ptrdiff_t >( count ) );
    }
    ends[ count++ ] = 1.F;
    float from = 0.F;
    for ( std::size_t i = 0; i < count; ++i )
    {
      const auto to = ends[ i ];
      if ( to <= from )
        continue;
      const auto contact = interval( axes, a, endA, b, endB, curve, from, to );
      from = to;
      if ( !contact )
        continue;
      const auto first = contact->m_time;
      const auto normal = contact->m_normal;
      const float offset = first * ( first - 1.F );
      auto contactA = a;
      auto contactB = b;
      contactA.m_center =
          glm::mix( a.m_center, endA.m_center, first ) + offset * quadraticA;
      contactB.m_center =
          glm::mix( b.m_center, endB.m_center, first ) + offset * quadraticB;
      contactA.m_halfExtent =
          glm::mix( a.m_halfExtent, endA.m_halfExtent, first );
      contactB.m_halfExtent =
          glm::mix( b.m_halfExtent, endB.m_halfExtent, first );
      // The leading face of a rotating box can advance with a fixed centre.
      const auto direction = travel + ( 2.F * first - 1.F ) * curve;
      const float growth = radius( endA, normal ) + radius( endB, normal ) -
                           ( radius( a, normal ) + radius( b, normal ) );
      const float speed = glm::dot( direction, normal ) - growth;
      const bool approaching =
          speed < -1.e-6F || ( std::abs( speed ) <= 1.e-6F &&
                               glm::dot( curve, normal ) < -1.e-6F );
      auto endNormal = normal;
      if ( a.m_axes != endA.m_axes || b.m_axes != endB.m_axes )
      {
        const auto axis = separatingAxes( endA, endB )[ contact->m_axis ];
        if ( glm::length( axis ) > 1.e-6F )
          endNormal = glm::normalize( axis ) *
                      ( glm::dot( axis, normal ) < 0.F ? -1.F : 1.F );
      }
      return BoxHit{ .m_fraction = first,
                     .m_point = contactPoint( contactA, contactB ),
                     .m_normal = normal,
                     .m_approaching = !contact->m_tangent && approaching,
                     .m_endNormal = endNormal };
    }
    return std::nullopt;
  }
}  // namespace engine::game
