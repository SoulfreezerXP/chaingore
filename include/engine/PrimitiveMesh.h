#pragma once

#include <array>
#include <cmath>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <numbers>

#include "engine/Mesh3D.h"

namespace engine
{
inline auto appendPrimitiveVertex( Mesh3D& mesh, glm::vec3 p,
                                   glm::vec3 n, glm::vec2 uv ) -> void
{
  mesh.vertices.push_back( { .position = p, .normal = n, .uv = uv } );
}

inline auto boxMesh() -> Mesh3D
{
  Mesh3D data;
  data.hasTexCoords = true;
  constexpr std::array normals{ glm::vec3{ 1, 0, 0 }, glm::vec3{ -1, 0, 0 },
                                glm::vec3{ 0, 1, 0 }, glm::vec3{ 0, -1, 0 },
                                glm::vec3{ 0, 0, 1 }, glm::vec3{ 0, 0, -1 } };
  constexpr std::array corners{ glm::vec2{ 0, 0 }, glm::vec2{ 1, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 1 } };
  for ( const auto& n : normals )
  {
    const auto u = glm::normalize( glm::cross(
        std::abs( n.z ) > .5F ? glm::vec3{ 0, 1, 0 } : glm::vec3{ 0, 0, 1 },
        n ) );
    const auto v = glm::cross( n, u );
    for ( const auto& uv : corners )
    {
      appendPrimitiveVertex( data, n * .5F + u * ( uv.x - .5F ) + v * ( uv.y - .5F ), n,
                    uv );
    }
  }
  return data;
}

inline auto sphereMesh( int rings = 12, int slices = 16 ) -> Mesh3D
{
  Mesh3D data;
  data.hasTexCoords = true;
  constexpr float pi = std::numbers::pi_v<float>;
  constexpr std::array corners{ glm::vec2{ 0, 0 }, glm::vec2{ 1, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 1 } };
  for ( int j = 0; j < rings; ++j )
  {
    for ( int i = 0; i < slices; ++i )
    {
      for ( const auto& corner : corners )
      {
        const glm::vec2 uv{ ( static_cast<float>( i ) + corner.x ) /
                                static_cast<float>( slices ),
                            ( static_cast<float>( j ) + corner.y ) /
                                static_cast<float>( rings ) };
        const auto theta = uv.x * 2.0F * pi;
        const auto phi = uv.y * pi;
        const glm::vec3 n{ std::sin( phi ) * std::cos( theta ),
                           std::sin( phi ) * std::sin( theta ),
                           std::cos( phi ) };
        appendPrimitiveVertex( data, n * .5F, n, uv );
      }
    }
  }
  return data;
}

inline auto quadMesh() -> Mesh3D
{
  Mesh3D data;
  data.hasTexCoords = true;
  constexpr std::array corners{ glm::vec2{ 0, 0 }, glm::vec2{ 1, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 1 } };
  for ( const auto& uv : corners )
  {
    appendPrimitiveVertex( data, { uv.x - .5F, uv.y - .5F, 0 }, { 0, 0, 1 }, uv );
  }
  return data;
}
}  // namespace engine
