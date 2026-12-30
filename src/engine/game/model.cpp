#include "engine/game/model.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/asset_id.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"

namespace engine::game
{
  namespace
  {
    auto idByName( const auto& entries, std::string_view kind,
                   std::string_view name ) -> std::uint32_t
    {
      std::optional< std::uint32_t > found;
      for ( std::size_t i = 0; i < entries.size(); ++i )
      {
        if ( entries[ i ].m_name != name )
          continue;
        if ( found )
          throw std::invalid_argument( "Ambiguous " + std::string{ kind } +
                                       ": " + std::string{ name } );
        found = static_cast< std::uint32_t >( i );
      }
      if ( !found || name.empty() )
        throw std::invalid_argument( "Unknown " + std::string{ kind } + ": " +
                                     std::string{ name } );
      return *found;
    }

    auto localBounds( const Model::Data& model )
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

    struct JointReach
    {
      glm::vec3 m_translation{ 0.0F };
      float m_scale{};
      float m_radius{ -1.0F };
    };

    // Bound a translation or scale channel over the entire clip. Hermite
    // segments stay inside the convex hull of their four Bezier controls.
    auto channelExtent( const AnimationTrack& track, glm::vec3 origin )
        -> glm::vec3
    {
      glm::vec3 extent{ 0.0F };
      const auto value = [ &track ]( std::size_t i ) -> glm::vec3
      {
        return glm::make_vec3( track.m_values.at( i ).data() );
      };
      const bool cubic =
          track.m_interpolation == AnimationInterpolation::CubicSpline;
      for ( std::size_t i = 0; i < track.m_times.size(); ++i )
      {
        const auto point = value( cubic ? 3 * i + 1 : i ) - origin;
        extent = glm::max( extent, glm::abs( point ) );
        if ( cubic && i > 0 )
        {
          const float dt =
              ( track.m_times[ i ] - track.m_times[ i - 1 ] ) / 3.0F;
          const auto outgoing =
              value( 3 * i - 2 ) - origin + dt * value( 3 * i - 1 );
          const auto incoming = point - dt * value( 3 * i );
          extent = glm::max(
              extent, glm::max( glm::abs( outgoing ), glm::abs( incoming ) ) );
        }
      }
      return extent;
    }

    auto largestAxis( glm::vec3 v ) -> float
    {
      return std::max( { v.x, v.y, v.z } );
    }

    auto animationDimensions( const Model& model ) -> glm::vec3
    {
      const auto& data = model.data();
      auto dimensions = model.naturalDimensions();
      if ( data.m_animations.empty() && data.m_collisionMeshTemplate.empty() )
        return dimensions;

      // Root translations are relative to the fixed model centre. Child
      // translations are relative to their parent joint. Blends and overlays
      // interpolate channels within these component-wise limits.
      const auto origin = [ & ]( std::size_t i ) -> glm::vec3
      {
        return data.m_bones.at( i ).m_parentIndex < 0 ? model.localCenter()
                                                      : glm::vec3{ 0.0F };
      };
      std::vector< JointReach > joints( data.m_bones.size() );
      for ( const auto i : model.boneOrder() )
      {
        const auto& bone = data.m_bones[ i ];
        joints[ i ].m_translation = glm::abs(
            glm::make_vec3( bone.m_translation.data() ) - origin( i ) );
        joints[ i ].m_scale =
            largestAxis( glm::abs( glm::make_vec3( bone.m_scale.data() ) ) );
      }
      for ( const auto& clip : data.m_animations )
        for ( const auto& track : clip.m_tracks )
        {
          auto& joint = joints.at( track.m_boneIndex );
          if ( track.m_path == AnimationPath::Translation )
            joint.m_translation =
                glm::max( joint.m_translation,
                          channelExtent( track, origin( track.m_boneIndex ) ) );
          else if ( track.m_path == AnimationPath::Scale )
            joint.m_scale = std::max(
                joint.m_scale,
                largestAxis( channelExtent( track, glm::vec3{ 0.0F } ) ) );
        }

      // Each positive skin influence must fit independently. Their weighted
      // average then fits too. Unweighted vertices use the shader's part bone.
      const auto include = [ & ]( std::size_t i, const Vertex& vertex ) -> void
      {
        const auto inverse =
            glm::make_mat4( data.m_bones.at( i ).m_inverseBind.data() );
        const glm::vec3 local{ inverse * glm::vec4{ vertex.m_position, 1.0F } };
        joints[ i ].m_radius =
            std::max( joints[ i ].m_radius, glm::length( local ) );
      };
      for ( const auto& part : data.m_parts )
        for ( const auto& vertex : part.mesh().m_vertices )
        {
          bool weighted = false;
          for ( std::size_t j = 0; j < vertex.m_weights.size(); ++j )
            if ( vertex.m_weights[ j ] > 0.0F )
            {
              include( vertex.m_joints[ j ], vertex );
              weighted = true;
            }
          if ( !weighted && part.boneIndex() >= 0 )
            include( static_cast< std::size_t >( part.boneIndex() ), vertex );
        }

      // Collision shapes can extend beyond the skin.
      // Bound their centres and edges once, including non-uniform joint scale.
      for ( const auto& shapeTemplate : data.m_collisionMeshTemplate )
      {
        const auto half = .5F * shapeTemplate.m_size;
        if ( shapeTemplate.m_boneIndex < 0 )
        {
          const auto extent =
              glm::abs( shapeTemplate.m_center - model.localCenter() ) +
              glm::length( half );
          dimensions = glm::max( dimensions, 2.F * extent );
        }
        else
        {
          auto& joint = joints.at(
              static_cast< std::size_t >( shapeTemplate.m_boneIndex ) );
          const auto radius =
              glm::length( shapeTemplate.m_center ) + half.x + half.y + half.z;
          joint.m_radius = std::max( joint.m_radius, radius );
        }
      }

      // Propagate spheres from leaves to roots. Rotation preserves radius,
      // including rotations between keys, blended clips and rendered frames.
      for ( const auto i : std::views::reverse( model.boneOrder() ) )
      {
        const auto& joint = joints[ i ];
        if ( joint.m_radius < 0.0F )
          continue;
        const float radius = joint.m_radius * joint.m_scale;
        const auto parent = data.m_bones[ i ].m_parentIndex;
        if ( parent < 0 )
          dimensions =
              glm::max( dimensions, 2.0F * ( joint.m_translation + radius ) );
        else
        {
          auto& reach = joints[ static_cast< std::size_t >( parent ) ].m_radius;
          reach =
              std::max( reach, glm::length( joint.m_translation ) + radius );
        }
      }
      return dimensions;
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

  auto Model::Part::mesh() const -> const Mesh&
  {
    return m_mesh;
  }

  auto Model::Part::materialId() const -> AssetId
  {
    return m_material->id();
  }

  auto Model::Part::boneIndex() const -> std::int32_t
  {
    return m_boneIndex;
  }

  Model::Model( AssetId id, Data data )
      : m_id{ id }, m_data{ std::move( data ) }
  {
    // Keep the asset's joint indices intact, but evaluate parents first.
    const auto& bones = m_data.m_bones;
    std::vector< std::vector< std::uint32_t > > children( bones.size() );
    for ( std::uint32_t i = 0; i < bones.size(); ++i )
    {
      const auto parent = bones[ i ].m_parentIndex;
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

    if ( m_data.m_dimensions )
    {
      m_localCenter = m_data.m_dimensions->m_center;
      m_naturalDimensions = m_data.m_dimensions->m_naturalDimensions;
      m_maxDimensions = m_data.m_dimensions->m_maxDimensions;
      return;
    }

    // Procedural models and older native assets have no baked bounds.
    const auto [minimum, maximum] = localBounds( m_data );
    m_localCenter = ( minimum + maximum ) * 0.5F;
    m_naturalDimensions = maximum - minimum;
    m_maxDimensions = animationDimensions( *this );
  }

  auto Model::data() const -> const Data&
  {
    return m_data;
  }

  auto Model::getBoneIdByName( std::string_view name ) const -> std::uint32_t
  {
    return idByName( m_data.m_bones, "bone", name );
  }

  auto Model::getAnimationIdByName( std::string_view name ) const
      -> std::uint32_t
  {
    return idByName( m_data.m_animations, "animation", name );
  }

  auto Model::getCollisionShapeIdByName( std::string_view name ) const
      -> std::uint32_t
  {
    return idByName( m_data.m_collisionMeshTemplate, "collision shape", name );
  }

  auto Model::boneOrder() const -> const std::vector< std::uint32_t >&
  {
    return m_boneOrder;
  }

  auto Model::localCenter() const -> glm::vec3
  {
    return m_localCenter;
  }

  auto Model::id() const -> AssetId
  {
    return m_id;
  }

  auto Model::naturalDimensions() const -> glm::vec3
  {
    return m_naturalDimensions;
  }

  auto Model::maxDimensions() const -> glm::vec3
  {
    return m_maxDimensions;
  }

  auto Model::maxDimensionsOffset() const -> glm::vec3
  {
    return m_data.m_dimensions ? m_data.m_dimensions->m_maxDimensionsOffset
                               : glm::vec3{ 0.0F };
  }
}  // namespace engine::game
