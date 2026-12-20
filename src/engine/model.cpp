#include "engine/model.h"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/material.h"
#include "engine/mesh.h"

namespace engine
{
  Model::Part::Part( Mesh mesh, std::shared_ptr< const Material > material,
                     std::int32_t boneIndex )
      : m_mesh{ std::move( mesh ) },
        m_material{ std::move( material ) },
        m_boneIndex{ boneIndex }
  {
    if ( !m_material )
    {
      throw std::invalid_argument( "Model part requires a material" );
    }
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
}  // namespace engine
