#pragma once

#include <algorithm>
#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <optional>

namespace chaingore
{
  // Entry fraction of a finite segment in a box centred at the local origin.
  [[nodiscard]] inline auto segmentBoxEntry( glm::vec3 origin, glm::vec3 delta,
                                             glm::vec3 half )
      -> std::optional< float >
  {
    float first = 0.0F, last = 1.0F;
    for ( int axis = 0; axis < 3; ++axis )
    {
      if ( std::abs( delta[ axis ] ) < 1.0e-6F )
      {
        if ( std::abs( origin[ axis ] ) > half[ axis ] )
          return std::nullopt;
        continue;
      }
      const float a = ( -half[ axis ] - origin[ axis ] ) / delta[ axis ];
      const float b = ( half[ axis ] - origin[ axis ] ) / delta[ axis ];
      first = std::max( first, std::min( a, b ) );
      last = std::min( last, std::max( a, b ) );
      if ( first > last )
        return std::nullopt;
    }
    return first;
  }
}  // namespace chaingore
