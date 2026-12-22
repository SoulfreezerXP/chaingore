#include "engine/model_creator.h"

#include <cmath>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/collision_shape.h"
#include "engine/material.h"
#include "engine/mesh.h"
#include "engine/model.h"

namespace engine
{
  namespace
  {
    // Half-axes u and v are ordered so their cross product points outward.
    auto addFace( Mesh& mesh, glm::vec3 center, glm::vec3 u, glm::vec3 v,
                  glm::vec3 normal ) -> void
    {
      const auto first = static_cast< std::uint32_t >( mesh.m_vertices.size() );

      mesh.m_vertices.push_back( Vertex{ .m_position = center - u - v,
                                         .m_normal = normal,
                                         .m_uv = { 0.0F, 1.0F } } );
      mesh.m_vertices.push_back( Vertex{ .m_position = center + u - v,
                                         .m_normal = normal,
                                         .m_uv = { 1.0F, 1.0F } } );
      mesh.m_vertices.push_back( Vertex{ .m_position = center + u + v,
                                         .m_normal = normal,
                                         .m_uv = { 1.0F, 0.0F } } );
      mesh.m_vertices.push_back( Vertex{ .m_position = center - u + v,
                                         .m_normal = normal,
                                         .m_uv = { 0.0F, 0.0F } } );

      mesh.m_indices.insert( mesh.m_indices.end(),
                             { first, first + 1U, first + 2U,
                               first, first + 2U, first + 3U } );
    }
  }  // namespace

  auto ModelCreator::create( std::string id, ModelShape shape,
                             glm::vec3 dimensions,
                             std::shared_ptr< const Material > material ) -> Model
  {
    if ( shape != ModelShape::Box )
      throw std::invalid_argument( "Unsupported model shape" );

    if ( !std::isfinite( dimensions.x ) || dimensions.x <= 0.0F ||
         !std::isfinite( dimensions.y ) || dimensions.y <= 0.0F ||
         !std::isfinite( dimensions.z ) || dimensions.z <= 0.0F )
      throw std::invalid_argument( "Box dimensions must be positive and finite" );

    const auto half = dimensions * 0.5F;
    const glm::vec3 x{ half.x, 0.0F, 0.0F };
    const glm::vec3 y{ 0.0F, half.y, 0.0F };
    const glm::vec3 z{ 0.0F, 0.0F, half.z };

    Mesh mesh;
    mesh.m_vertices.reserve( 24 );
    mesh.m_indices.reserve( 36 );

    addFace( mesh, x, -z, y, { 1.0F, 0.0F, 0.0F } );
    addFace( mesh, -x, z, y, { -1.0F, 0.0F, 0.0F } );
    addFace( mesh, y, x, -z, { 0.0F, 1.0F, 0.0F } );
    addFace( mesh, -y, x, z, { 0.0F, -1.0F, 0.0F } );
    addFace( mesh, z, x, y, { 0.0F, 0.0F, 1.0F } );
    addFace( mesh, -z, -x, y, { 0.0F, 0.0F, -1.0F } );

    Model model{ std::move( id ) };
    model.m_parts.emplace_back( std::move( mesh ), std::move( material ) );
    model.m_collisionShapes.push_back( CollisionShape{ .m_halfExtent = half } );

    model.updateLocalCenter();

    return model;
  }
}  // namespace engine
