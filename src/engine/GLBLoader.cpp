#include "engine/GLBLoader.h"
#include "engine/Mesh3D.h"

#include <cgltf.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <glm/geometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/matrix.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace engine
{
namespace
{
auto engineAxes( const glm::vec3& value ) -> glm::vec3
{
  return { value.x, -value.z, value.y };
}

auto normalizedOrUp( const glm::vec3& value ) -> glm::vec3
{
  const auto squaredLength = glm::dot( value, value );
  if ( !std::isfinite( squaredLength ) || squaredLength <= 0.0F )
  {
    return { 0.0F, 0.0F, 1.0F };
  }
  return value / std::sqrt( squaredLength );
}

auto appendPrimitive( const cgltf_primitive& primitive, const glm::mat4& world,
                      std::vector<Mesh3D>& output ) -> bool
{
  if ( primitive.type != cgltf_primitive_type_triangles ) return false;
  const auto* positions = cgltf_find_accessor( &primitive, cgltf_attribute_type_position, 0 );
  const auto* normals = cgltf_find_accessor( &primitive, cgltf_attribute_type_normal, 0 );
  const auto* uvs = cgltf_find_accessor( &primitive, cgltf_attribute_type_texcoord, 0 );
  const auto* colors = cgltf_find_accessor( &primitive, cgltf_attribute_type_color, 0 );
  if ( positions == nullptr ) return false;
  if ( ( normals != nullptr && positions->count != normals->count ) ||
       ( uvs != nullptr && positions->count != uvs->count ) ||
       ( colors != nullptr && ( positions->count != colors->count ||
         ( colors->type != cgltf_type_vec3 && colors->type != cgltf_type_vec4 ) ) ) ) return false;

  const auto count = primitive.indices != nullptr ? primitive.indices->count : positions->count;
  if ( count == 0 || count % 3U != 0U || count > 3000000U ) return false;
  const glm::mat3 linear{ world };
  const auto determinant = glm::determinant( linear );
  if ( std::abs( determinant ) < 1.e-8F ) return false;
  const auto normalMatrix = glm::transpose( glm::inverse( linear ) );

  Mesh3D part{
      .material = primitive.material != nullptr && primitive.material->name != nullptr
          ? std::string{ primitive.material->name } : std::string{},
      .baseColor = glm::vec4{ 1.0F },
      .hasTexCoords = uvs != nullptr,
      .hasVertexColors = colors != nullptr,
      .hasBaseColorTexture = false,
      .vertices = {}, .indices = {} };
  if ( primitive.material != nullptr )
  {
    const auto& pbr = primitive.material->pbr_metallic_roughness;
    if ( primitive.material->has_pbr_metallic_roughness )
    {
      part.baseColor = glm::make_vec4( pbr.base_color_factor );
      part.hasBaseColorTexture = pbr.base_color_texture.texture != nullptr;
    }
  }

  // Preserve shared source vertices when supplied normals allow indexed geometry.
  const bool indexed = primitive.indices != nullptr && normals != nullptr;
  constexpr auto unmapped = std::numeric_limits<std::uint32_t>::max();
  std::vector<std::uint32_t> mapping;
  if ( indexed )
  {
    if ( positions->count > 3000000U ) return false;
    mapping.resize( positions->count, unmapped );
    part.indices.reserve( count );
  }
  part.vertices.reserve( indexed ? positions->count : count );
  for ( cgltf_size i = 0; i < count; ++i )
  {
    const auto index = primitive.indices != nullptr ? cgltf_accessor_read_index( primitive.indices, i ) : i;
    if ( index >= positions->count ) return false;
    if ( indexed && mapping.at( index ) != unmapped )
    {
      part.indices.push_back( mapping.at( index ) );
      continue;
    }
    std::array<float, 3> p{};
    if ( cgltf_accessor_read_float( positions, index, p.data(), p.size() ) == 0 ) return false;
    const auto position = world * glm::vec4{ p.at( 0 ), p.at( 1 ), p.at( 2 ), 1.0F };
    Vertex3D vertex;
    vertex.position = engineAxes( glm::vec3{ position } );
    if ( normals != nullptr )
    {
      std::array<float, 3> n{};
      if ( cgltf_accessor_read_float( normals, index, n.data(), n.size() ) == 0 ) return false;
      vertex.normal = normalizedOrUp( engineAxes( normalMatrix * glm::vec3{ n.at( 0 ), n.at( 1 ), n.at( 2 ) } ) );
    }
    if ( uvs != nullptr )
    {
      std::array<float, 2> uv{};
      if ( cgltf_accessor_read_float( uvs, index, uv.data(), uv.size() ) == 0 ) return false;
      // Preserve the engine's existing image-upload V convention.
      vertex.uv = { uv.at( 0 ), 1.0F - uv.at( 1 ) };
    }
    if ( colors != nullptr )
    {
      std::array<float, 4> color{ 1.0F, 1.0F, 1.0F, 1.0F };
      if ( cgltf_accessor_read_float( colors, index, color.data(), color.size() ) == 0 ) return false;
      vertex.color = { color.at( 0 ), color.at( 1 ), color.at( 2 ),
                       colors->type == cgltf_type_vec4 ? color.at( 3 ) : 1.0F };
    }
    if ( indexed )
    {
      mapping.at( index ) = static_cast<std::uint32_t>( part.vertices.size() );
      part.indices.push_back( mapping.at( index ) );
    }
    part.vertices.push_back( vertex );
  }

  // Missing normals are resolved once on the CPU, not during rendering.
  // glTF specifies flat face normals for this case. Keep supplied normals.
  if ( normals == nullptr )
  {
    for ( std::size_t i = 0; i < part.vertices.size(); i += 3U )
    {
      auto& a = part.vertices.at( i );
      auto& b = part.vertices.at( i + 1U );
      auto& c = part.vertices.at( i + 2U );
      const auto cross = glm::cross( b.position - a.position, c.position - a.position );
      const auto normal = normalizedOrUp( determinant < 0.0F ? -cross : cross );
      a.normal = normal;
      b.normal = normal;
      c.normal = normal;
    }
  }
  output.push_back( std::move( part ) );
  return true;
}

auto appendNode(const cgltf_node& node, std::vector<Mesh3D>& output) -> bool
{
  if (node.skin!=nullptr) return false;
  if (node.mesh!=nullptr)
  {
    std::array<float,16> transform{};
    cgltf_node_transform_world(&node,transform.data());
    const auto world=glm::make_mat4(transform.data());
    for (cgltf_size i=0;i<node.mesh->primitives_count;++i)
    {
      if (!appendPrimitive(node.mesh->primitives[i],world,output)) return false;
    }
  }
  return true;
}
} // namespace

auto loadGLB(const char* path) -> std::vector<Mesh3D>
{
  const cgltf_options options{};
  cgltf_data* raw=nullptr;
  if (cgltf_parse_file(&options,path,&raw)!=cgltf_result_success) return {};
  const std::unique_ptr<cgltf_data,decltype(&cgltf_free)> data{raw,&cgltf_free};
  if (data->file_type!=cgltf_file_type_glb ||
      cgltf_load_buffers(&options,data.get(),path)!=cgltf_result_success ||
      cgltf_validate(data.get())!=cgltf_result_success) return {};
  const auto* scene=data->scene;
  if (scene==nullptr && data->scenes_count>0) scene=&data->scenes[0];
  if (scene==nullptr) return {};
  std::vector<Mesh3D> parts;
  std::vector<const cgltf_node*> pending;
  pending.reserve(data->nodes_count);
  for (cgltf_size i=0;i<scene->nodes_count;++i)
  {
    pending.push_back(scene->nodes[i]);
  }
  while (!pending.empty())
  {
    const auto* node=pending.back();
    pending.pop_back();
    if (!appendNode(*node,parts))
    {
      std::cerr<<"Unsupported static GLB primitive: "<<path<<'\n';
      return {};
    }
    for (cgltf_size i=0;i<node->children_count;++i)
    {
      pending.push_back(node->children[i]);
    }
  }
  return parts;
}
} // namespace engine
