#include "engine/model_extender.h"

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/mesh.h"
#include "engine/model.h"

namespace engine
{
  auto ModelExtender::extend( std::string id, const Model& model,
                               glm::vec3 step, std::uint32_t count ) -> Model
  {
    if ( count == 0 || !model.m_bones.empty() ||
         !model.m_animations.empty() )
    {
      throw std::invalid_argument( "Expected a static model and a positive count" );
    }

    Model result{ std::move( id ) };
    result.m_parts.reserve( model.m_parts.size() );

    for ( const auto& source : model.m_parts )
    {
      auto& target = result.m_parts.emplace_back( Mesh{}, source.material() );

      const auto& vertices = source.mesh().m_vertices;
      const auto& indices = source.mesh().m_indices;

      if ( vertices.size() >
               std::numeric_limits< std::uint32_t >::max() / count ||
           indices.size() > target.mesh().m_indices.max_size() / count )
      {
        throw std::length_error( "Extended mesh is too large" );
      }

      for ( const auto index : indices )
      {
        if ( index >= vertices.size() )
        {
          throw std::invalid_argument( "Invalid source mesh index" );
        }
      }

      target.mesh().m_vertices.reserve( vertices.size() * count );
      target.mesh().m_indices.reserve( indices.size() * count );

      for ( std::uint32_t i = 0; i < count; ++i )
      {
        const auto translation = step * static_cast< float >( i );
        const auto indexOffset =
            static_cast< std::uint32_t >( target.mesh().m_vertices.size() );

        for ( auto vertex : vertices )
        {
          // Preserve the original UVs, normals and colors.
          vertex.m_position += translation;
          target.mesh().m_vertices.push_back( vertex );
        }

        for ( const auto index : indices )
        {
          target.mesh().m_indices.push_back( indexOffset + index );
        }
      }
    }

    if ( model.m_collisionShapes.size() >
         result.m_collisionShapes.max_size() / count )
    {
      throw std::length_error( "Extended collision geometry is too large" );
    }

    result.m_collisionShapes.reserve( model.m_collisionShapes.size() * count );
    if ( !model.m_collisionShapes.empty() )
    {
      for ( std::uint32_t i = 0; i < count; ++i )
      {
        const auto translation = step * static_cast< float >( i );
        for ( auto shape : model.m_collisionShapes )
        {
          shape.m_offset += translation;
          result.m_collisionShapes.push_back( shape );
        }
      }
    }

    // Future destruction fragments must follow the same translations.
    return result;
  }
}  // namespace engine
