#include "engine/game/collision_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <optional>

namespace engine::game
{
  // Clip the segment in [0,1] against the three oriented slab pairs.
  auto intersectSegment( const OrientedBox& box, glm::vec3 origin,
                         glm::vec3 end ) -> std::optional< SegmentHit >
  {
    const auto delta = end - origin;
    // A negative entry means the segment started inside the box. It
    // obstructs sight but has no entry face on which to leave a mark.
    SegmentHit hit{ .m_fraction = -1.F, .m_normal = {}, .m_up = {} };
    float exit = 1.F;
    for ( int i = 0; i < 3; ++i )
    {
      const auto& axis = box.m_axes[ static_cast< std::size_t >( i ) ];
      const auto distance = glm::dot( box.m_center - origin, axis );
      const auto extent = box.m_halfExtent[ i ];
      const auto speed = glm::dot( delta, axis );
      if ( std::abs( speed ) < 1.e-6F )
      {
        if ( std::abs( distance ) > extent )
          return {};
        continue;
      }
      const auto a = ( distance - extent ) / speed;
      const auto b = ( distance + extent ) / speed;
      const auto enter = std::min( a, b );
      if ( enter > hit.m_fraction )
      {
        hit.m_fraction = enter;
        hit.m_normal = speed > 0.F ? -axis : axis;
        hit.m_up = i == 1 ? ( speed > 0.F ? box.m_axes[ 2 ] : -box.m_axes[ 2 ] )
                          : box.m_axes[ 1 ];
      }
      exit = std::min( exit, std::max( a, b ) );
      if ( exit < 0.F || hit.m_fraction > exit )
        return {};
    }
    return hit;
  }
}  // namespace engine::game
