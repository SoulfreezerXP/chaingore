#include "engine/GLBLoader.h"

#include <cgltf.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/matrix.hpp>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/Mesh3D.h"
#include "engine/Model3D.h"
#include "engine/TextureStore.h"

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

struct Import
{
  const char* path;
  const cgltf_data& data;
  TextureStore& textures;
};
auto imageResource( const Import& source, const cgltf_texture_view& view,
                    TextureRef& target, Material& material ) -> bool
{
  if ( view.texture == nullptr ) return true;
  if ( view.texcoord != 0 || view.has_transform ) return false;
  const auto* image = view.texture->image;
  if ( image == nullptr ) return false;
  if ( const auto* sampler = view.texture->sampler )
  {
    if ( sampler->wrap_s == cgltf_wrap_mode_mirrored_repeat ||
         sampler->wrap_t == cgltf_wrap_mode_mirrored_repeat )
      return false;
    material.clampU = sampler->wrap_s == cgltf_wrap_mode_clamp_to_edge;
    material.clampV = sampler->wrap_t == cgltf_wrap_mode_clamp_to_edge;
  }
  if ( const auto* buffer = image->buffer_view )
  {
    if ( !image->mime_type ||
         std::string_view{ image->mime_type } != "image/png" )
      return false;
    const auto* bytes = cgltf_buffer_view_data( buffer );
    if ( bytes == nullptr ) return false;
    const auto key = std::string{ source.path } + "#image/" +
                     std::to_string( cgltf_image_index( &source.data, image ) );
    target = source.textures.decodePNG(
        key, std::span<const std::uint8_t>{ bytes, buffer->size } );
  }
  else if ( image->uri != nullptr )
  {
    const auto path =
        std::filesystem::path{ source.path }.parent_path() / image->uri;
    if ( path.extension() != ".png" ) return false;
    target = source.textures.loadPNG( path.generic_string() );
  }
  return target != nullptr;
}
auto appendPrimitive( const cgltf_primitive& primitive, const glm::mat4& world,
                      std::vector<ImportedPrimitive>& output,
                      const Import& source ) -> bool
{
  if ( primitive.type != cgltf_primitive_type_triangles ) return false;
  const auto* positions =
      cgltf_find_accessor( &primitive, cgltf_attribute_type_position, 0 );
  const auto* normals =
      cgltf_find_accessor( &primitive, cgltf_attribute_type_normal, 0 );
  const auto* uvs =
      cgltf_find_accessor( &primitive, cgltf_attribute_type_texcoord, 0 );
  const auto* colors =
      cgltf_find_accessor( &primitive, cgltf_attribute_type_color, 0 );
  if ( positions == nullptr || positions->type != cgltf_type_vec3 ||
       primitive.targets_count != 0 ||
       ( normals && normals->type != cgltf_type_vec3 ) ||
       ( uvs && uvs->type != cgltf_type_vec2 ) )
    return false;
  if ( ( normals != nullptr && positions->count != normals->count ) ||
       ( uvs != nullptr && positions->count != uvs->count ) ||
       ( colors != nullptr && ( positions->count != colors->count ||
                                ( colors->type != cgltf_type_vec3 &&
                                  colors->type != cgltf_type_vec4 ) ) ) )
    return false;

  const auto count = primitive.indices != nullptr ? primitive.indices->count
                                                  : positions->count;
  if ( count == 0 || count % 3U != 0U || count > 3000000U ) return false;
  const glm::mat3 linear{ world };
  const auto determinant = glm::determinant( linear );
  if ( !std::isfinite( determinant ) || std::abs( determinant ) < 1.e-8F )
    return false;
  const auto normalMatrix = glm::transpose( glm::inverse( linear ) );

  ImportedPrimitive result;
  auto& part = result.geometry;
  part.hasTexCoords = uvs != nullptr;
  part.hasVertexColors = colors != nullptr;
  if ( const auto* mat = primitive.material )
  {
    if ( mat->name != nullptr ) result.binding = mat->name;
    auto& material = result.material;
    material.alphaCutoff = mat->alpha_cutoff;
    if ( mat->alpha_mode == cgltf_alpha_mode_mask )
      material.alphaMode = AlphaMode::Mask;
    if ( mat->alpha_mode == cgltf_alpha_mode_blend )
      material.alphaMode = AlphaMode::Blend;
    const auto& pbr = mat->pbr_metallic_roughness;
    if ( mat->has_pbr_metallic_roughness )
      material.baseColor = glm::make_vec4( pbr.base_color_factor );
    if ( mat->normal_texture.texture )
      material.normalScale = mat->normal_texture.scale;
    if ( !imageResource( source, pbr.base_color_texture, material.albedo,
                         material ) ||
         !imageResource( source, mat->normal_texture, material.normalMap,
                         material ) ||
         ( !uvs && ( material.albedo || material.normalMap ) ) )
    {
      std::cerr << "Expected PNG and TEXCOORD_0 without texture transforms: "
                << source.path << '\n';
      return false;
    }
  }

  // Preserve shared source vertices when supplied normals allow indexed
  // geometry.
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
    const auto corner = determinant >= 0.F || i % 3U == 0U
                            ? i
                            : ( i % 3U == 1U ? i + 1U : i - 1U );
    const auto index = primitive.indices ? cgltf_accessor_read_index(
                                               primitive.indices, corner )
                                         : corner;
    if ( index >= positions->count ) return false;
    if ( indexed && mapping.at( index ) != unmapped )
    {
      part.indices.push_back( mapping.at( index ) );
      continue;
    }
    std::array<float, 3> p{};
    if ( cgltf_accessor_read_float( positions, index, p.data(), p.size() ) ==
         0 )
      return false;
    const auto position =
        world * glm::vec4{ p.at( 0 ), p.at( 1 ), p.at( 2 ), 1.0F };
    Vertex3D vertex;
    vertex.position = engineAxes( glm::vec3{ position } );
    if ( normals != nullptr )
    {
      std::array<float, 3> n{};
      if ( cgltf_accessor_read_float( normals, index, n.data(), n.size() ) ==
           0 )
        return false;
      if ( !std::isfinite( n[ 0 ] ) || !std::isfinite( n[ 1 ] ) ||
           !std::isfinite( n[ 2 ] ) )
        return false;
      vertex.normal = normalizedOrUp( engineAxes(
          normalMatrix * glm::vec3{ n.at( 0 ), n.at( 1 ), n.at( 2 ) } ) );
    }
    if ( uvs != nullptr )
    {
      std::array<float, 2> uv{};
      if ( cgltf_accessor_read_float( uvs, index, uv.data(), uv.size() ) == 0 )
        return false;
      // Preserve the engine's existing image-upload V convention.
      vertex.uv = { uv.at( 0 ), 1.0F - uv.at( 1 ) };
    }
    if ( colors != nullptr )
    {
      std::array<float, 4> color{ 1.0F, 1.0F, 1.0F, 1.0F };
      if ( cgltf_accessor_read_float( colors, index, color.data(),
                                      color.size() ) == 0 )
        return false;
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
      const auto cross =
          glm::cross( b.position - a.position, c.position - a.position );
      const auto normal = normalizedOrUp( cross );
      a.normal = normal;
      b.normal = normal;
      c.normal = normal;
    }
  }
  output.push_back( std::move( result ) );
  return true;
}

auto appendNode( const cgltf_node& node, std::vector<ImportedPrimitive>& output,
                 const Import& source ) -> bool
{
  if ( node.skin != nullptr ) return false;
  if ( node.mesh != nullptr )
  {
    std::array<float, 16> transform{};
    cgltf_node_transform_world( &node, transform.data() );
    const auto world = glm::make_mat4( transform.data() );
    for ( cgltf_size i = 0; i < node.mesh->primitives_count; ++i )
    {
      if ( !appendPrimitive( node.mesh->primitives[ i ], world, output,
                             source ) )
        return false;
    }
  }
  return true;
}
}  // namespace

auto loadGLB( const char* path, TextureStore& store )
    -> std::vector<ImportedPrimitive>
{
  const cgltf_options options{};
  cgltf_data* raw = nullptr;
  if ( cgltf_parse_file( &options, path, &raw ) != cgltf_result_success )
    return {};
  const std::unique_ptr<cgltf_data, decltype( &cgltf_free )> data{
      raw, &cgltf_free };
  if ( data->file_type != cgltf_file_type_glb ||
       cgltf_load_buffers( &options, data.get(), path ) !=
           cgltf_result_success ||
       cgltf_validate( data.get() ) != cgltf_result_success )
    return {};
  if ( data->skins_count || data->animations_count ||
       data->extensions_required_count )
  {
    std::cerr << "Unsupported skin, animation or required extension: " << path
              << '\n';
    return {};
  }
  const auto* scene = data->scene;
  if ( scene == nullptr && data->scenes_count > 0 ) scene = &data->scenes[ 0 ];
  if ( scene == nullptr ) return {};
  std::vector<ImportedPrimitive> parts;
  std::vector<const cgltf_node*> pending;
  pending.reserve( data->nodes_count );
  for ( cgltf_size i = 0; i < scene->nodes_count; ++i )
  {
    pending.push_back( scene->nodes[ i ] );
  }
  while ( !pending.empty() )
  {
    const auto* node = pending.back();
    pending.pop_back();
    if ( !appendNode(
             *node, parts,
             Import{ .path = path, .data = *data, .textures = store } ) )
    {
      std::cerr << "Unsupported static GLB primitive: " << path << '\n';
      return {};
    }
    for ( cgltf_size i = 0; i < node->children_count; ++i )
    {
      pending.push_back( node->children[ i ] );
    }
  }
  return parts;
}
}  // namespace engine
