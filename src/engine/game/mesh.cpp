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
                  glm::vec2 maskUvExtents ) -> void
    {
      const auto first = static_cast< std::uint32_t >( mesh.m_vertices.size() );

      mesh.m_vertices.push_back( Vertex{ .m_position = center - u - v,
                                         .m_normal = normal,
                                         .m_surfaceUv = { 0.0F, surfaceUvExtents.y },
                                         .m_maskUv = { 0.0F, maskUvExtents.y } } );
      mesh.m_vertices.push_back( Vertex{ .m_position = center + u - v,
                                         .m_normal = normal,
                                         .m_surfaceUv = { surfaceUvExtents.x, surfaceUvExtents.y },
                                         .m_maskUv = { maskUvExtents.x, maskUvExtents.y } } );
      mesh.m_vertices.push_back( Vertex{ .m_position = center + u + v,
                                         .m_normal = normal,
                                         .m_surfaceUv = { surfaceUvExtents.x, 0.0F },
                                         .m_maskUv = { maskUvExtents.x, 0.0F } } );
      mesh.m_vertices.push_back( Vertex{ .m_position = center - u + v,
                                         .m_normal = normal,
                                         .m_surfaceUv = { 0.0F, 0.0F },
                                         .m_maskUv = { 0.0F, 0.0F } } );

      mesh.m_indices.insert( mesh.m_indices.end(),
                             { first, first + 1U, first + 2U,
                               first, first + 2U, first + 3U } );
    }
  }  // namespace

  auto Mesh::createBox( glm::vec3 dimensions, glm::vec3 surfaceUvExtents,
                        glm::vec3 maskUvExtents ) -> Mesh
  {
    if ( !std::isfinite( dimensions.x ) || dimensions.x <= 0.0F ||
         !std::isfinite( dimensions.y ) || dimensions.y <= 0.0F ||
         !std::isfinite( dimensions.z ) || dimensions.z <= 0.0F )
      throw std::invalid_argument( "Box dimensions must be positive and finite" );

    for ( const auto& extents : { surfaceUvExtents, maskUvExtents } )
      if ( !std::isfinite( extents.x ) || !std::isfinite( extents.y ) ||
           !std::isfinite( extents.z ) )
        throw std::invalid_argument( "Box UV extents must be finite" );

    const auto half = dimensions * 0.5F;
    const glm::vec3 x{ half.x, 0.0F, 0.0F };
    const glm::vec3 y{ 0.0F, half.y, 0.0F };
    const glm::vec3 z{ 0.0F, 0.0F, half.z };

    Mesh mesh;
    mesh.m_vertices.reserve( 24 );
    mesh.m_indices.reserve( 36 );

    addFace( mesh, x, -z, y, { 1.0F, 0.0F, 0.0F },
             { surfaceUvExtents.z, surfaceUvExtents.y },
             { maskUvExtents.z, maskUvExtents.y } );
    addFace( mesh, -x, z, y, { -1.0F, 0.0F, 0.0F },
             { surfaceUvExtents.z, surfaceUvExtents.y },
             { maskUvExtents.z, maskUvExtents.y } );
    addFace( mesh, y, x, -z, { 0.0F, 1.0F, 0.0F },
             { surfaceUvExtents.x, surfaceUvExtents.z },
             { maskUvExtents.x, maskUvExtents.z } );
    addFace( mesh, -y, x, z, { 0.0F, -1.0F, 0.0F },
             { surfaceUvExtents.x, surfaceUvExtents.z },
             { maskUvExtents.x, maskUvExtents.z } );
    addFace( mesh, z, x, y, { 0.0F, 0.0F, 1.0F },
             { surfaceUvExtents.x, surfaceUvExtents.y },
             { maskUvExtents.x, maskUvExtents.y } );
    addFace( mesh, -z, -x, y, { 0.0F, 0.0F, -1.0F },
             { surfaceUvExtents.x, surfaceUvExtents.y },
             { maskUvExtents.x, maskUvExtents.y } );

    return mesh;
  }
}  // namespace engine::game
