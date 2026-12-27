#include "engine/game/mesh.h"

#include <cmath>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <initializer_list>
#include <stdexcept>

namespace engine::game
{
  namespace
  {
    // Half-axes u and v are ordered so their cross product points outward.
    auto addFace( Mesh& mesh, glm::vec3 center, glm::vec3 u, glm::vec3 v,
                  glm::vec3 normal, glm::vec2 surfaceUvExtents,
                  glm::vec2 maskUvExtents, glm::vec2 uvMin, glm::vec2 uvMax )
        -> void
    {
      const auto first = static_cast< std::uint32_t >( mesh.m_vertices.size() );

      const auto corner = [ & ]( glm::vec3 position, glm::vec2 uv ) -> void
      {
        mesh.m_vertices.push_back( Vertex{ .m_position = position,
                                           .m_normal = normal,
                                           .m_surfaceUv = uv * surfaceUvExtents,
                                           .m_maskUv = uv * maskUvExtents } );
      };
      corner( center - u - v, { uvMin.x, uvMax.y } );
      corner( center + u - v, uvMax );
      corner( center + u + v, { uvMax.x, uvMin.y } );
      corner( center - u + v, uvMin );

      mesh.m_indices.insert( mesh.m_indices.end(),
                             { first, first + 1U, first + 2U,
                               first, first + 2U, first + 3U } );
    }
  }  // namespace

  auto Mesh::createBox( glm::vec3 dimensions, glm::vec3 surfaceUvExtents,
                        glm::vec3 maskUvExtents, BoxUvRegion region ) -> Mesh
  {
    if ( !std::isfinite( dimensions.x ) || dimensions.x <= 0.0F ||
         !std::isfinite( dimensions.y ) || dimensions.y <= 0.0F ||
         !std::isfinite( dimensions.z ) || dimensions.z <= 0.0F )
      throw std::invalid_argument( "Box dimensions must be positive and finite" );

    for ( const auto& extents : { surfaceUvExtents, maskUvExtents } )
      if ( !std::isfinite( extents.x ) || !std::isfinite( extents.y ) ||
           !std::isfinite( extents.z ) )
        throw std::invalid_argument( "Box UV extents must be finite" );

    const auto lo = region.m_min;
    const auto hi = region.m_max;
    for ( int axis = 0; axis < 3; ++axis )
      if ( !( 0.0F <= lo[ axis ] && lo[ axis ] < hi[ axis ] &&
              hi[ axis ] <= 1.0F ) )
        throw std::invalid_argument(
            "Box UV region must have positive extents within [0, 1]" );

    // A reversed face axis reads the interval from the opposite end of the box.
    const auto reversedLo = 1.0F - hi;
    const auto reversedHi = 1.0F - lo;
    const auto half = dimensions * 0.5F;
    const glm::vec3 x{ half.x, 0.0F, 0.0F };
    const glm::vec3 y{ 0.0F, half.y, 0.0F };
    const glm::vec3 z{ 0.0F, 0.0F, half.z };

    Mesh mesh;
    mesh.m_vertices.reserve( 24 );
    mesh.m_indices.reserve( 36 );

    addFace( mesh, x, -z, y, { 1.0F, 0.0F, 0.0F },
             { surfaceUvExtents.z, surfaceUvExtents.y },
             { maskUvExtents.z, maskUvExtents.y },
             { reversedLo.z, reversedLo.y }, { reversedHi.z, reversedHi.y } );
    addFace( mesh, -x, z, y, { -1.0F, 0.0F, 0.0F },
             { surfaceUvExtents.z, surfaceUvExtents.y },
             { maskUvExtents.z, maskUvExtents.y }, { lo.z, reversedLo.y },
             { hi.z, reversedHi.y } );
    addFace( mesh, y, x, -z, { 0.0F, 1.0F, 0.0F },
             { surfaceUvExtents.x, surfaceUvExtents.z },
             { maskUvExtents.x, maskUvExtents.z }, { lo.x, lo.z },
             { hi.x, hi.z } );
    addFace( mesh, -y, x, z, { 0.0F, -1.0F, 0.0F },
             { surfaceUvExtents.x, surfaceUvExtents.z },
             { maskUvExtents.x, maskUvExtents.z }, { lo.x, reversedLo.z },
             { hi.x, reversedHi.z } );
    addFace( mesh, z, x, y, { 0.0F, 0.0F, 1.0F },
             { surfaceUvExtents.x, surfaceUvExtents.y },
             { maskUvExtents.x, maskUvExtents.y }, { lo.x, reversedLo.y },
             { hi.x, reversedHi.y } );
    addFace( mesh, -z, -x, y, { 0.0F, 0.0F, -1.0F },
             { surfaceUvExtents.x, surfaceUvExtents.y },
             { maskUvExtents.x, maskUvExtents.y },
             { reversedLo.x, reversedLo.y }, { reversedHi.x, reversedHi.y } );

    return mesh;
  }
}  // namespace engine::game
