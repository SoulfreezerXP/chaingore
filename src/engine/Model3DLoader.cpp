#include "engine/Model3DLoader.h"

#include <cmath>
#include <glm/common.hpp>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <iostream>
#include <memory>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/GLBLoader.h"
#include "engine/Mesh3D.h"
#include "engine/Model3D.h"
#include "engine/PrimitiveMesh.h"
#include "engine/TextureStore.h"

namespace engine
{
namespace
{
auto quad() -> std::vector<ImportedPrimitive>
{
  ImportedPrimitive imported;
  imported.geometry = quadMesh();
  std::vector<ImportedPrimitive> parts;
  parts.push_back( std::move( imported ) );
  return parts;
}
auto resolve( const std::filesystem::path& directory,
              const std::string& filename ) -> std::string
{
  return ( directory / filename ).lexically_normal().generic_string();
}
auto readNumber( const nlohmann::json& definition, const char* key,
                 float& value ) -> bool
{
  if ( !definition.contains( key ) ) return true;
  if ( !definition.at( key ).is_number() ) return false;
  value = definition.at( key ).get<float>();
  return std::isfinite( value );
}
auto readVector( const nlohmann::json& values, glm::vec4& target ) -> bool
{
  if ( !values.is_array() || values.size() != 4U ) return false;
  for ( int i = 0; i < 4; ++i )
  {
    const auto& value = values.at( static_cast<std::size_t>( i ) );
    if ( !value.is_number() ) return false;
    target[i] = value.get<float>();
    if ( !std::isfinite( target[i] ) ) return false;
  }
  return true;
}
auto loadMapping( const nlohmann::json& definition, TextureMapping& mapping ) -> bool
{
  if ( !definition.is_object() ) return false;
  if ( definition.contains( "projection" ) )
  {
    if ( !definition.at( "projection" ).is_string() ) return false;
    const auto name = definition.at( "projection" ).get<std::string>();
    if ( name == "mesh" ) mapping.projection = TextureProjection::Mesh;
    else if ( name == "world" ) mapping.projection = TextureProjection::World;
    else if ( name == "ground" ) mapping.projection = TextureProjection::Ground;
    else if ( name == "scaled" ) mapping.projection = TextureProjection::Scaled;
    else return false;
  }
  if ( !readNumber( definition, "frequency", mapping.frequency ) ||
       mapping.frequency <= 0.F ) return false;
  if ( definition.contains( "uvTransform" ) &&
       !readVector( definition.at( "uvTransform" ), mapping.uvTransform ) )
    return false;
  for ( const auto* key : { "clampU", "clampV" } )
    if ( definition.contains( key ) && !definition.at( key ).is_boolean() )
      return false;
  mapping.clampU = definition.value( "clampU", mapping.clampU );
  mapping.clampV = definition.value( "clampV", mapping.clampV );
  return true;
}
auto loadLayer( const nlohmann::json& definition,
                const std::filesystem::path& directory, TextureStore& store,
                MaterialLayer& layer ) -> bool
{
  if ( !definition.is_object() ) return false;
  for ( const auto* key : { "colorTexture", "normalTexture", "blendMaskTexture" } )
  {
    if ( !definition.contains( key ) ) continue;
    auto* target = &layer.colorTexture;
    if ( std::string_view{ key } == "normalTexture" ) target = &layer.normalTexture;
    if ( std::string_view{ key } == "blendMaskTexture" ) target = &layer.blendMaskTexture;
    if ( definition.at( key ).is_null() )
    {
      target->reset();
      continue;
    }
    if ( !definition.at( key ).is_string() ) return false;
    *target = store.loadPNG(
        resolve( directory, definition.at( key ).get<std::string>() ) );
    if ( !*target ) return false;
  }
  if ( !readNumber( definition, "normalScale", layer.normalScale ) ||
       !readNumber( definition, "blendWeight", layer.blendWeight ) ||
       layer.normalScale < 0.F || layer.blendWeight < 0.F ||
       layer.blendWeight > 1.F ) return false;
  if ( definition.contains( "textureMapping" ) &&
       !loadMapping( definition.at( "textureMapping" ), layer.textureMapping ) )
    return false;
  if ( definition.contains( "blendMaskMapping" ) &&
       !loadMapping( definition.at( "blendMaskMapping" ), layer.blendMaskMapping ) )
    return false;
  if ( definition.contains( "textureContentSize" ) )
  {
    const auto& size = definition.at( "textureContentSize" );
    if ( !layer.colorTexture || !size.is_array() || size.size() != 2 ||
         !size.at( 0 ).is_number_unsigned() ||
         !size.at( 1 ).is_number_unsigned() )
      return false;
    const auto w = static_cast<float>( layer.colorTexture->width() );
    const auto h = static_cast<float>( layer.colorTexture->height() );
    const auto x = size.at( 0 ).get<float>(), y = size.at( 1 ).get<float>();
    if ( x < 1 || y < 1 || x > w || y > h ) return false;
    layer.textureMapping.uvTransform = { .5F / w, .5F / h, ( x - 1.F ) / w, ( y - 1.F ) / h };
  }
  return true;
}
auto loadMaterial( const nlohmann::json& definition,
                   const std::filesystem::path& directory, TextureStore& store,
                   Material& material ) -> bool
{
  if ( !definition.is_object() ) return false;
  if ( definition.contains( "color" ) &&
       !readVector( definition.at( "color" ), material.color ) ) return false;
  if ( definition.contains( "layers" ) )
  {
    const auto& layers = definition.at( "layers" );
    if ( !layers.is_array() || layers.empty() ) return false;
    material.layers.resize( layers.size() );
    for ( std::size_t i = 0; i < layers.size(); ++i )
      if ( !loadLayer( layers.at( i ), directory, store, material.layers.at( i ) ) )
        return false;
    if ( material.layers.front().blendMaskTexture ||
         material.layers.front().blendWeight != 1.F ) return false;
  }
  if ( !readNumber( definition, "keyLightSpecularStrength", material.keyLightSpecularStrength ) ||
       !readNumber( definition, "pointLightSpecularStrength", material.pointLightSpecularStrength ) ||
       !readNumber( definition, "alphaCutoff", material.alphaCutoff ) ) return false;
  if ( !definition.contains( "alphaMode" ) ) return true;
  if ( !definition.at( "alphaMode" ).is_string() ) return false;
  const auto alpha = definition.at( "alphaMode" ).get<std::string>();
  if ( alpha == "blend" ) material.alphaMode = AlphaMode::Blend;
  else if ( alpha == "mask" ) material.alphaMode = AlphaMode::Mask;
  else if ( alpha == "opaque" ) material.alphaMode = AlphaMode::Opaque;
  else return false;
  return true;
}
auto correctAxes( const nlohmann::json& metadata,
                  std::vector<ImportedPrimitive>& parts ) -> bool
{
  if ( !metadata.contains( "axisCorrection" ) ) return true;
  const auto& values = metadata.at( "axisCorrection" );
  if ( !values.is_array() || values.size() != 9U ) return false;
  glm::mat3 correction{ 1.0F };
  for ( int column = 0; column < 3; ++column )
    for ( int row = 0; row < 3; ++row )
    {
      const auto& value = values.at( static_cast<std::size_t>( column ) * 3U +
                                     static_cast<std::size_t>( row ) );
      if ( !value.is_number() ) return false;
      correction[ column ][ row ] = value.get<float>();
      if ( !std::isfinite( correction[ column ][ row ] ) ) return false;
    }
  const auto determinant = glm::determinant( correction );
  if ( !std::isfinite( determinant ) || std::abs( determinant ) < 1.e-8F )
    return false;
  const auto normalMatrix = glm::transpose( glm::inverse( correction ) );
  for ( auto& imported : parts )
  {
    auto& part = imported.geometry;
    for ( auto& vertex : part.vertices )
    {
      vertex.position = correction * vertex.position;
      vertex.normal = glm::normalize( normalMatrix * vertex.normal );
    }
    if ( determinant < 0.0F )
    {
      if ( part.indices.empty() )
      {
        for ( std::size_t i = 0; i < part.vertices.size(); i += 3U )
          std::swap( part.vertices.at( i + 1U ), part.vertices.at( i + 2U ) );
      }
      else
      {
        for ( std::size_t i = 0; i < part.indices.size(); i += 3U )
          std::swap( part.indices.at( i + 1U ), part.indices.at( i + 2U ) );
      }
    }
  }
  return true;
}
auto fitToHeight( Model3D& model, float height ) -> bool
{
  if ( !model.bounds || model.skeleton || !std::isfinite( height ) ||
       height <= 0.F )
    return false;
  auto& bounds = *model.bounds;
  const auto extent = bounds.maximum - bounds.minimum;
  if ( extent.z <= 0.F ) return false;
  const float scale = height / extent.z;
  if ( !std::isfinite( scale ) || scale <= 0.F ) return false;
  const glm::vec3 origin =
      bounds.minimum + glm::vec3{ extent.x * .5F, extent.y * .5F, 0.F };
  for ( auto& mesh : model.meshes )
    for ( auto& vertex : mesh.geometry.vertices )
      vertex.position = ( vertex.position - origin ) * scale;
  bounds.minimum = ( bounds.minimum - origin ) * scale;
  bounds.maximum = ( bounds.maximum - origin ) * scale;
  return true;
}
}  // namespace
auto Model3DLoader::load( const std::string& directory, std::size_t id )
    -> ModelRef
{
  const std::filesystem::path folder{ directory };
  std::ifstream input{ folder / "model.json" };
  const auto metadata = nlohmann::json::parse( input, nullptr, false );
  if ( !metadata.is_object() || !metadata.contains( "geometry" ) ||
       !metadata.at( "geometry" ).is_string() )
  {
    std::cerr << "Invalid model manifest: " << directory << '\n';
    return {};
  }
  const auto geometry = metadata.at( "geometry" ).get<std::string>();
  const auto path = resolve( folder, geometry );
  Skeleton skeleton;
  auto parts =
      geometry == "quad" ? quad() : loadGLB( path.c_str(), m_textures, &skeleton );
  // A skinned asset must use the canonical engine axes for both mesh and rig.
  if ( parts.empty() || ( !skeleton.joints.empty() && metadata.contains( "axisCorrection" ) ) ||
       !correctAxes( metadata, parts ) )
  {
    std::cerr << "Invalid geometry: " << path << '\n';
    return {};
  }
  Model3D model{ .id = id, .name = folder.filename().string(), .meshes = {} };
  if ( !skeleton.joints.empty() ) model.skeleton = std::move( skeleton );
  const auto definitions =
      metadata.value( "materials", nlohmann::json::object() );
  const auto fallback = metadata.value( "defaultMaterial", metadata );
  if ( !definitions.is_object() || !fallback.is_object() ) return {};
  model.meshes.reserve( parts.size() );
  for ( auto& part : parts )
  {
    auto& material = part.material;
    for ( const auto& v : part.geometry.vertices )
    {
      for ( const float value :
            { v.position.x, v.position.y, v.position.z, v.normal.x, v.normal.y,
              v.normal.z, v.uv.x, v.uv.y, v.color.x, v.color.y, v.color.z,
              v.color.w } )
        if ( !std::isfinite( value ) ) return {};
      if ( !model.bounds )
        model.bounds = ModelBounds{ .minimum = v.position, .maximum = v.position };
      else
      {
        model.bounds->minimum = glm::min( model.bounds->minimum, v.position );
        model.bounds->maximum = glm::max( model.bounds->maximum, v.position );
      }
    }
    const auto found = definitions.find( part.binding );
    if ( !loadMaterial( found == definitions.end() ? fallback : *found, folder,
                        m_textures, material ) )
    {
      std::cerr << "Cannot load material in " << directory << '\n';
      return {};
    }
    model.meshes.push_back( { .geometry = std::move( part.geometry ),
                              .material = std::move( material ) } );
  }
  if ( const auto height = metadata.find( "targetHeight" );
       height != metadata.end() )
  {
    if ( !height->is_number() || !fitToHeight( model, height->get<float>() ) )
    {
      std::cerr << "Invalid static targetHeight in " << directory << '\n';
      return {};
    }
  }
  std::cout << "GLB loaded: " << path << " (" << model.meshes.size()
            << " primitives)\n";
  return std::make_shared<const Model3D>( std::move( model ) );
}
}  // namespace engine
