#include "engine/game/model.h"

#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/game/material.h"
#include "engine/game/mesh.h"

namespace engine::game
{
  namespace
  {
    auto localBounds( const Model& model )
        -> std::pair< glm::vec3, glm::vec3 >
    {
      glm::vec3 minimum{ 0.0F };
      glm::vec3 maximum{ 0.0F };
      bool first{ true };

      for ( const auto& part : model.m_parts )
      {
        for ( const auto& vertex : part.mesh().m_vertices )
        {
          if ( first )
          {
            minimum = maximum = vertex.m_position;
            first = false;
          }
          else
          {
            minimum = glm::min( minimum, vertex.m_position );
            maximum = glm::max( maximum, vertex.m_position );
          }
        }
      }

      return { minimum, maximum };
    }
  }  // namespace

  Model::Part::Part( Mesh mesh, std::shared_ptr< const Material > material,
                     std::int32_t boneIndex )
      : m_mesh{ std::move( mesh ) },
        m_material{ std::move( material ) },
        m_boneIndex{ boneIndex }
  {
    if ( !m_material )
      throw std::invalid_argument( "Model part requires a material" );
  }

  auto Model::Part::mesh() -> Mesh&
  {
    return m_mesh;
  }

  auto Model::Part::mesh() const -> const Mesh&
  {
    return m_mesh;
  }

  auto Model::Part::material() const -> const std::shared_ptr< const Material >&
  {
    return m_material;
  }

  auto Model::Part::boneIndex() const -> std::int32_t
  {
    return m_boneIndex;
  }

  Model::Model( std::string id ) : m_id{ std::move( id ) }
  {
  }

  auto Model::id() const -> const std::string&
  {
    return m_id;
  }

  auto Model::naturalDimensions() const -> glm::vec3
  {
    const auto [minimum, maximum] = localBounds( *this );

    return maximum - minimum;
  }

  auto Model::updateLocalCenter() -> void
  {
    const auto [minimum, maximum] = localBounds( *this );

    m_localCenter = ( minimum + maximum ) * 0.5F;
  }
}  // namespace engine::game
