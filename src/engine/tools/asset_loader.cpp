#include "asset_loader.h"

#include <png.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <glm/ext/quaternion_geometric.hpp>
#include <ios>
#include <istream>
#include <memory>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/sound.h"
#include "engine/game/texture.h"

namespace engine::tools
{
  namespace
  {
    using Json = nlohmann::json;
    using Path = std::filesystem::path;

    auto checkedAssetName( std::string_view name ) -> std::string
    {
      if ( name.empty() || name.size() > 128 || name.front() == '.' ||
           name.back() == '.' ||
           name.find_first_not_of(
               "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRS"
               "TUVWXYZ0123456789_.-" ) != std::string_view::npos )
      {
        throw std::invalid_argument( "Invalid asset name: " + std::string{ name } );
      }

      return std::string{ name };
    }

    // Leading slash denotes the asset root, never the host filesystem root.
    auto resolveReference( const Path& root, const Path& folder,
                           std::string_view reference ) -> Path
    {
      if ( reference.empty() ||
           reference.find_first_of( "\\:" ) != std::string_view::npos ||
           reference.find( "//" ) != std::string_view::npos )
      {
        throw std::invalid_argument( "Invalid asset reference: " +
                                     std::string{ reference } );
      }

      const auto rooted = reference.front() == '/';
      const Path relative{
          std::string{ rooted ? reference.substr( 1 ) : reference } };

      if ( relative.empty() || relative.is_absolute() )
      {
        throw std::invalid_argument( "Invalid asset reference: " +
                                     std::string{ reference } );
      }

      for ( const auto& component : relative )
      {
        if ( component == ".." || component == "." )
        {
          throw std::invalid_argument( "Invalid asset reference: " +
                                       std::string{ reference } );
        }
      }

      return ( rooted ? root : folder ) / relative;
    }

    auto sharedMaterialName( const Path& root, const Path& folder,
                             const std::string& reference ) -> std::string
    {
      if ( reference.empty() || reference.back() != '/' )
      {
        throw std::invalid_argument(
            "Material reference must name a directory: " + reference );
      }

      const auto path =
          resolveReference( root, folder, reference ).parent_path();
      const auto name = checkedAssetName( path.filename().string() );

      if ( path != root / "materials" / name )
      {
        throw std::invalid_argument( "Material must be under /materials/: " +
                                     reference );
      }

      return name;
    }

    auto sharedTextureName( const Path& root, const Path& folder,
                            const std::string& reference ) -> std::string
    {
      const auto path = resolveReference( root, folder, reference );
      const auto name = checkedAssetName( path.stem().string() );

      if ( path != root / "textures" / ( name + ".png" ) )
      {
        throw std::invalid_argument( "Texture must be under /textures/: " +
                                     reference );
      }

      return name;
    }

    auto readJson( const Path& path ) -> Json
    {
      std::ifstream input{ path };

      if ( !input )
        throw std::runtime_error( "Cannot read " + path.generic_string() );

      return Json::parse( input );
    }

    auto checkManifest( const Json& json, const std::string& name ) -> void
    {
      if ( json.at( "version" ) != 2 || json.at( "id" ) != name )
        throw std::runtime_error( "Invalid native asset manifest: " + name );
    }

    auto readU32( std::istream& in ) -> std::uint32_t
    {
      std::uint32_t value{};

      for ( unsigned shift = 0; shift < 32; shift += 8 )
      {
        const auto byte = in.get();

        if ( byte == std::istream::traits_type::eof() )
          throw std::runtime_error( "Truncated native asset" );

        value |= static_cast< std::uint32_t >( byte ) << shift;
      }

      return value;
    }

    auto readFloat( std::istream& in ) -> float
    {
      const auto value = std::bit_cast< float >( readU32( in ) );

      if ( !std::isfinite( value ) )
        throw std::runtime_error( "Non-finite asset value" );

      return value;
    }

    auto readCount( std::istream& in, std::uint32_t limit ) -> std::uint32_t
    {
      const auto count = readU32( in );

      if ( count > limit )
        throw std::length_error( "Native asset count exceeds limit" );

      return count;
    }

    template < std::size_t N >
    auto readArray( std::istream& in ) -> std::array< float, N >
    {
      std::array< float, N > values{};

      for ( auto& value : values ) value = readFloat( in );

      return values;
    }

    auto readString( std::istream& in ) -> std::string
    {
      std::string value( readCount( in, 65536 ), '\0' );

      if ( !in.read( value.data(),
                     static_cast< std::streamsize >( value.size() ) ) )
      {
        throw std::runtime_error( "Truncated asset string" );
      }

      return value;
    }

    auto openRead( const Path& path, std::uint32_t magic,
                   std::uint32_t version ) -> std::ifstream
    {
      std::ifstream in{ path, std::ios::binary };

      if ( !in || readU32( in ) != magic || readU32( in ) != version )
      {
        throw std::runtime_error( "Invalid binary asset: " +
                                  path.generic_string() );
      }

      return in;
    }

    auto finishRead( std::istream& in ) -> void
    {
      if ( in.peek() != std::istream::traits_type::eof() || in.bad() )
        throw std::runtime_error( "Unexpected binary asset data" );
    }

    constexpr std::uint32_t meshMagic{ 0x48534d43 };       // CMSH
    constexpr std::uint32_t collisionMagic{ 0x4c434743 };  // CGCL
    constexpr std::uint32_t dimensionsMagic{ 0x44424743 };     // CGBD
    constexpr std::uint32_t boneMagic{ 0x4e424743 };       // CGBN
    constexpr std::uint32_t animationMagic{ 0x4e414743 };  // CGAN

    auto loadMesh( const Path& path ) -> game::Mesh
    {
      auto in = openRead( path, meshMagic, 2 );
      const auto vertexCount = readCount( in, 10000000 );
      const auto indexCount = readCount( in, 30000000 );

      if ( std::filesystem::file_size( path ) !=
               16ULL + 88ULL * vertexCount + 4ULL * indexCount ||
           indexCount % 3 != 0 )
      {
        throw std::runtime_error( "Invalid mesh binary size or topology" );
      }

      game::Mesh mesh;
      mesh.m_vertices.resize( vertexCount );
      mesh.m_indices.resize( indexCount );

      for ( auto& v : mesh.m_vertices )
      {
        v.m_position = { readFloat( in ), readFloat( in ), readFloat( in ) };
        v.m_normal = { readFloat( in ), readFloat( in ), readFloat( in ) };
        v.m_surfaceUv = { readFloat( in ), readFloat( in ) };
        v.m_color = { readFloat( in ), readFloat( in ), readFloat( in ),
                      readFloat( in ) };
        for ( auto& joint : v.m_joints ) joint = readU32( in );
        v.m_weights = readArray< 4 >( in );
        v.m_maskUv = { readFloat( in ), readFloat( in ) };
      }

      for ( auto& i : mesh.m_indices )
      {
        i = readU32( in );
        if ( i >= vertexCount )
          throw std::runtime_error( "Invalid mesh index" );
      }

      finishRead( in );

      return mesh;
    }

    auto loadDimensions( const Path& path ) -> game::Model::Dimensions
    {
      std::ifstream in{ path, std::ios::binary };
      if ( !in || readU32( in ) != dimensionsMagic )
        throw std::runtime_error( "Invalid model dimensions: " +
                                  path.generic_string() );
      const auto version = readU32( in );
      if ( version != 1 && version != 2 )
        throw std::runtime_error( "Unsupported model dimensions version" );
      const auto vector = [ &in ]() -> glm::vec3
      {
        return { readFloat( in ), readFloat( in ), readFloat( in ) };
      };
      const game::Model::Dimensions dimensions{
          .m_center = vector(),
          .m_naturalDimensions = vector(),
          .m_maxDimensions = vector(),
          .m_maxDimensionsOffset = version == 2 ? vector() : glm::vec3{ 0.F } };
      finishRead( in );
      for ( int i = 0; i < 3; ++i )
        if ( dimensions.m_naturalDimensions[ i ] < 0.F ||
             dimensions.m_maxDimensions[ i ] -
                     2.F * std::abs( dimensions.m_maxDimensionsOffset[ i ] ) <
                 dimensions.m_naturalDimensions[ i ] )
          throw std::runtime_error( "Invalid model dimensions" );
      return dimensions;
    }

    auto loadBones( const Path& path ) -> std::vector< game::Bone >
    {
      auto in = openRead( path, boneMagic, 1 );
      std::vector< game::Bone > bones( readCount( in, 65536 ) );

      for ( auto& bone : bones )
      {
        bone.m_name = readString( in );
        bone.m_parentIndex = std::bit_cast< std::int32_t >( readU32( in ) );

        if ( bone.m_parentIndex < -1 ||
             ( bone.m_parentIndex >= 0 &&
               static_cast< std::size_t >( bone.m_parentIndex ) >=
                   bones.size() ) )
        {
          throw std::runtime_error( "Invalid bone parent" );
        }

        bone.m_translation = readArray< 3 >( in );
        bone.m_rotation = readArray< 4 >( in );
        bone.m_scale = readArray< 3 >( in );
        bone.m_inverseBind = readArray< 16 >( in );
      }

      finishRead( in );

      return bones;
    }

    auto loadCollisionMeshTemplate( const Path& path, std::size_t boneCount )
        -> std::vector< game::CollisionShapeTemplate >
    {
      auto in = openRead( path, collisionMagic, 1 );
      std::vector< game::CollisionShapeTemplate > meshTemplate(
          readCount( in, 65536 ) );
      if ( meshTemplate.empty() )
        throw std::runtime_error( "Empty collision mesh template" );
      std::unordered_set< std::string > names;
      for ( auto& shapeTemplate : meshTemplate )
      {
        shapeTemplate.m_name = readString( in );
        shapeTemplate.m_boneIndex =
            std::bit_cast< std::int32_t >( readU32( in ) );
        shapeTemplate.m_center = { readFloat( in ), readFloat( in ),
                                   readFloat( in ) };
        shapeTemplate.m_size = { readFloat( in ), readFloat( in ),
                                 readFloat( in ) };
        const auto q = readArray< 4 >( in );
        shapeTemplate.m_rotation = glm::quat{ q[ 3 ], q[ 0 ], q[ 1 ], q[ 2 ] };
        if ( shapeTemplate.m_name.empty() ||
             !names.insert( shapeTemplate.m_name ).second ||
             shapeTemplate.m_boneIndex < -1 ||
             std::cmp_greater_equal( shapeTemplate.m_boneIndex, boneCount ) ||
             shapeTemplate.m_size.x <= 0.F || shapeTemplate.m_size.y <= 0.F ||
             shapeTemplate.m_size.z <= 0.F ||
             std::abs( glm::length( shapeTemplate.m_rotation ) - 1.F ) >
                 .00002F )
          throw std::runtime_error( "Invalid collision shape template: " +
                                    shapeTemplate.m_name );
      }
      finishRead( in );
      return meshTemplate;
    }

    auto loadAnimations( const Path& path, std::size_t boneCount )
        -> std::vector< game::Animation >
    {
      auto in = openRead( path, animationMagic, 1 );
      std::vector< game::Animation > animations( readCount( in, 4096 ) );

      for ( auto& animation : animations )
      {
        animation.m_name = readString( in );
        animation.m_tracks.resize( readCount( in, 65536 ) );

        for ( auto& track : animation.m_tracks )
        {
          track.m_boneIndex = readU32( in );
          const auto channel = readU32( in );
          const auto interpolation = readU32( in );

          if ( track.m_boneIndex >= boneCount || channel > 2 || interpolation > 2 )
            throw std::runtime_error( "Invalid animation channel" );

          track.m_path = static_cast< game::AnimationPath >( channel );
          track.m_interpolation =
              static_cast< game::AnimationInterpolation >( interpolation );
          track.m_times.resize( readCount( in, 1000000 ) );
          for ( auto& time : track.m_times ) time = readFloat( in );
          track.m_values.resize( readCount( in, 3000000 ) );

          if ( track.m_values.size() !=
               track.m_times.size() * ( interpolation == 2 ? 3U : 1U ) )
          {
            throw std::runtime_error( "Invalid animation sample count" );
          }

          for ( auto& value : track.m_values ) value = readArray< 4 >( in );
        }
      }

      finishRead( in );

      return animations;
    }

    auto readTextureWrap( const Json& item, const char* field ) -> game::TextureWrap
    {
      const auto value = item.value( field, std::string{ "clampToEdge" } );

      if ( value == "clampToEdge" )
        return game::TextureWrap::ClampToEdge;
      if ( value == "repeat" )
        return game::TextureWrap::Repeat;

      throw std::runtime_error( "Invalid texture wrap: " + value );
    }

    auto readPng( const Path& path ) -> game::Texture::Data
    {
      png_image image{};
      image.version = PNG_IMAGE_VERSION;
      const auto name = path.string();

      if ( png_image_begin_read_from_file( &image, name.c_str() ) == 0 )
        throw std::runtime_error( "Cannot read PNG: " + name );

      image.format = PNG_FORMAT_RGBA;
      const auto width = image.width;
      const auto height = image.height;

      if ( width == 0 || height == 0 || width > 16384 || height > 16384 )
      {
        png_image_free( &image );
        throw std::runtime_error( "Invalid PNG dimensions: " + name );
      }

      std::vector< std::uint8_t > pixels;
      try
      {
        pixels.resize( static_cast< std::size_t >( width ) * height * 4U );
        if ( png_image_finish_read( &image, nullptr, pixels.data(), 0,
                                    nullptr ) == 0 )
        {
          throw std::runtime_error( "Cannot decode PNG: " + name );
        }
      }
      catch ( ... )
      {
        png_image_free( &image );
        throw;
      }

      png_image_free( &image );

      return { .m_width = width, .m_height = height, .m_pixels = std::move( pixels ) };
    }
  }  // namespace

  AssetLoader::AssetLoader( std::filesystem::path rootDirectory )
      : m_rootDirectory{ std::move( rootDirectory ) }
  {
  }

  auto AssetLoader::readSoundData( std::string_view name ) const
      -> game::Sound::Data
  {
    const auto folder = m_rootDirectory / "sounds";
    const auto id = checkedAssetName( name );
    const auto wav = folder / ( id + ".wav" );
    const auto mp3 = folder / ( id + ".mp3" );
    const bool hasWav = std::filesystem::exists( wav );
    const bool hasMp3 = std::filesystem::exists( mp3 );
    if ( hasWav && hasMp3 )
      throw std::runtime_error( "Ambiguous sound ID: " + id );
    if ( !hasWav && !hasMp3 )
      throw std::runtime_error( "Missing sound: " + id );

    const auto& path = hasWav ? wav : mp3;
    std::ifstream input{ path, std::ios::binary | std::ios::ate };
    const std::streamoff size = input.tellg();
    if ( size <= 0 || !std::in_range< std::size_t >( size ) ||
         !std::in_range< std::streamsize >( size ) )
      throw std::runtime_error( "Invalid sound file: " +
                                path.generic_string() );

    game::Sound::Data bytes( static_cast< std::size_t >( size ) );
    input.seekg( 0 );
    if ( !input.read( bytes.data(), static_cast< std::streamsize >( size ) ) )
      throw std::runtime_error( "Cannot read sound: " + path.generic_string() );
    return bytes;
  }

  auto AssetLoader::hasModel( std::string_view name ) const -> bool
  {
    return std::filesystem::exists( m_rootDirectory / "models" / checkedAssetName( name ) /
                                    "model.json" );
  }

  auto AssetLoader::hasMaterial( std::string_view name ) const -> bool
  {
    return std::filesystem::exists( m_rootDirectory / "materials" / checkedAssetName( name ) /
                                    "material.json" );
  }

  auto AssetLoader::hasTexture( std::string_view name ) const -> bool
  {
    return std::filesystem::exists( m_rootDirectory / "textures" /
                                    ( checkedAssetName( name ) + ".png" ) );
  }

  auto AssetLoader::readTextureData( std::string_view name ) const
      -> game::Texture::Data
  {
    const auto key = checkedAssetName( name );

    return readPng( m_rootDirectory / "textures" / ( key + ".png" ) );
  }

  auto AssetLoader::readMaterialData(
      std::string_view name, game::AssetManagerInterface& assetManager ) const
      -> game::Material::Data
  {
    const auto key = checkedAssetName( name );

    const auto folder = m_rootDirectory / "materials" / key;
    const auto json = readJson( folder / "material.json" );
    checkManifest( json, key );

    game::Material::Data material;
    const auto color = json.at( "color" ).get< std::array< float, 4 > >();
    material.m_color = { color[ 0 ], color[ 1 ], color[ 2 ], color[ 3 ] };
    const auto alpha = json.at( "alphaMode" ).get< unsigned >();

    if ( alpha > 2 )
      throw std::runtime_error( "Invalid alpha mode: " + key );

    material.m_alphaMode = static_cast< game::AlphaMode >( alpha );
    material.m_alphaCutoff = json.at( "alphaCutoff" ).get< float >();
    material.m_specularStrength = json.at( "specularStrength" ).get< float >();
    material.m_roughness = json.at( "roughness" ).get< float >();

    for ( const auto& item : json.at( "layers" ) )
    {
      const auto loadReference =
          [ this, &assetManager, &item, &folder ](
              const char* field ) -> std::shared_ptr< const game::Texture >
      {
        const auto& reference = item.at( field );
        return reference.is_null() ? nullptr
                                   : assetManager.loadTexture( sharedTextureName(
                                         m_rootDirectory, folder,
                                         reference.get< std::string >() ) );
      };

      if ( item.contains( "surfaceUvScale" ) || item.contains( "blendMaskUvScale" ) )
        throw std::runtime_error( "Obsolete UV scale in material: " + key );
      material.m_layers.emplace_back( loadReference( "colorTexture" ),
                                      loadReference( "normalTexture" ),
                                      loadReference( "blendMaskTexture" ),
                                      readTextureWrap( item, "surfaceWrap" ),
                                      readTextureWrap( item, "blendMaskWrap" ),
                                      item.at( "normalScale" ).get< float >(),
                                      item.at( "blendWeight" ).get< float >() );
    }

    return material;
  }

  auto AssetLoader::readModelData(
      std::string_view name, game::AssetManagerInterface& assetManager ) const
      -> game::Model::Data
  {
    const auto key = checkedAssetName( name );
    const auto folder = m_rootDirectory / "models" / key;
    const auto json = readJson( folder / "model.json" );
    checkManifest( json, key );

    game::Model::Data model;
    // Early model packages used the same binary data under shorter keys.
    if ( ( json.contains( "dimensions" ) && json.contains( "bounds" ) ) ||
         ( json.contains( "collisionMesh" ) && json.contains( "collision" ) ) )
      throw std::runtime_error( "Ambiguous model files: " + key );
    const auto dimensionsKey =
        json.contains( "dimensions" ) ? "dimensions" : "bounds";
    if ( json.contains( dimensionsKey ) )
      model.m_dimensions = loadDimensions(
          resolveReference( m_rootDirectory, folder,
                            json.at( dimensionsKey ).get< std::string >() ) );

    if ( !json.at( "bones" ).is_null() )
    {
      model.m_bones = loadBones( resolveReference(
          m_rootDirectory, folder, json.at( "bones" ).get< std::string >() ) );
    }

    const auto meshKey =
        json.contains( "collisionMesh" ) ? "collisionMesh" : "collision";
    if ( json.contains( meshKey ) )
      model.m_collisionMeshTemplate = loadCollisionMeshTemplate(
          resolveReference( m_rootDirectory, folder,
                            json.at( meshKey ).get< std::string >() ),
          model.m_bones.size() );

    if ( !json.at( "animations" ).is_null() )
    {
      model.m_animations = loadAnimations(
          resolveReference( m_rootDirectory, folder,
                            json.at( "animations" ).get< std::string >() ),
          model.m_bones.size() );
    }

    for ( const auto& item : json.at( "parts" ) )
    {
      if ( item.at( "material" ).is_null() )
        throw std::runtime_error( "Model part requires a material: " + key );

      auto mesh = loadMesh( resolveReference(
          m_rootDirectory, folder, item.at( "mesh" ).get< std::string >() ) );
      auto material = assetManager.loadMaterial(
          sharedMaterialName( m_rootDirectory, folder,
                              item.at( "material" ).get< std::string >() ) );
      const auto boneIndex = item.at( "boneIndex" ).get< std::int32_t >();
      const auto& part = model.m_parts.emplace_back(
          std::move( mesh ), std::move( material ), boneIndex );

      if ( part.boneIndex() < -1 ||
           ( part.boneIndex() >= 0 &&
             static_cast< std::size_t >( part.boneIndex() ) >=
                 model.m_bones.size() ) )
      {
        throw std::runtime_error( "Invalid part bone index" );
      }

      for ( const auto& vertex : part.mesh().m_vertices )
      {
        for ( std::size_t i = 0; i < vertex.m_weights.size(); ++i )
        {
          if ( vertex.m_weights[ i ] != 0.0F &&
               vertex.m_joints[ i ] >= model.m_bones.size() )
          {
            throw std::runtime_error( "Invalid vertex joint index" );
          }
        }
      }
    }

    return model;
  }

}  // namespace engine::tools
