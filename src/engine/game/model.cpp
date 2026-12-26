#include "engine/game/model.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "engine/game/material.h"
#include "engine/game/mesh.h"

namespace engine::game
{
  namespace
  {
    auto localBounds( const Model::Data& model )
        -> std::pair< glm::vec3, glm::vec3 >
    {
      glm::vec3 minimum{ 0.0F };
      glm::vec3 maximum{ 0.0F };
      bool first{ true };

      for ( const auto& part : model.m_parts )
      {
        for ( const auto& vertex : part.mesh()->m_vertices )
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
      : m_mesh{ std::make_shared< const Mesh >( std::move( mesh ) ) },
        m_material{ std::move( material ) },
        m_boneIndex{ boneIndex }
  {
    if ( !m_material )
      throw std::invalid_argument( "Model part requires a material" );
  }

  auto Model::Part::mesh() const -> const std::shared_ptr< const Mesh >&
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

  Model::Model( std::string id, Data data )
      : m_id{ std::move( id ) }, m_data{ std::move( data ) }
  {
    // Keep the asset's joint indices intact, but evaluate parents first.
    const auto& bones = m_data.m_bones;
    std::vector< std::vector< std::uint32_t > > children( bones.size() );
    for ( std::uint32_t i = 0; i < bones.size(); ++i )
    {
      const auto parent = bones[ i ].m_parent;
      if ( parent < 0 )
        m_boneOrder.push_back( i );
      else
        children.at( static_cast< std::uint32_t >( parent ) ).push_back( i );
    }
    for ( std::size_t i = 0; i < m_boneOrder.size(); ++i )
    {
      const auto& next = children[ m_boneOrder[ i ] ];
      m_boneOrder.insert( m_boneOrder.end(), next.begin(), next.end() );
    }
    if ( m_boneOrder.size() != bones.size() )
      throw std::invalid_argument( "Cyclic bone hierarchy" );

    for ( auto& clip : m_data.m_animations )
      for ( const auto& track : clip.m_tracks )
      {
        const auto& times = track.m_times;
        if ( times.empty() || times.front() < 0.0F ||
             std::ranges::adjacent_find( times, std::greater_equal{} ) != times.end() )
          throw std::invalid_argument( "Invalid animation times: " + clip.m_name );

        clip.m_duration = std::max( clip.m_duration, times.back() );
      }

    const auto [minimum, maximum] = localBounds( m_data );
    m_localCenter = ( minimum + maximum ) * 0.5F;
    m_naturalDimensions = maximum - minimum;
  }

  auto Model::data() const -> const Data&
  {
    return m_data;
  }

  auto Model::boneOrder() const -> const std::vector< std::uint32_t >&
  {
    return m_boneOrder;
  }

  auto Model::localCenter() const -> glm::vec3
  {
    return m_localCenter;
  }

  auto Model::id() const -> const std::string&
  {
    return m_id;
  }

  auto Model::naturalDimensions() const -> glm::vec3
  {
    return m_naturalDimensions;
  }
}  // namespace engine::game
