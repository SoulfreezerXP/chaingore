#include "engine/model.h"

#include <cstdint>
#include <glm/common.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/material.h"
#include "engine/mesh.h"
#include "engine/spatial_bounds.h"

namespace engine
{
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
  auto Model::calculateVisualBounds() -> void
  {
    // Shared local bounds; calculated only after geometry construction.
    // TODO: Extend imported bounds to cover skeletal animation.
    m_visualBounds = {};
    bool first = true;
    for ( const auto& part : m_parts )
      for ( const auto& vertex : part.mesh().m_vertices )
      {
        if ( first )
        {
          m_visualBounds = { .m_minimum = vertex.m_position,
                            .m_maximum = vertex.m_position };
          first = false;
        }
        else
        {
          m_visualBounds.m_minimum =
              glm::min( m_visualBounds.m_minimum, vertex.m_position );
          m_visualBounds.m_maximum =
              glm::max( m_visualBounds.m_maximum, vertex.m_position );
        }
      }
  }

  auto Model::visualBounds() const -> const SpatialBounds&
  {
    return m_visualBounds;
  }
}  // namespace engine
