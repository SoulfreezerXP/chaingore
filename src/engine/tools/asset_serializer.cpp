#include "asset_serializer.h"

#include <png.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <glm/ext/vector_float2.hpp>
#include <initializer_list>
#include <ios>
#include <istream>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/bone.h"
#include "engine/game/collision_shape.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/texture.h"

namespace engine::tools
{
  namespace
  {
    using Json = nlohmann::json;
    using Path = std::filesystem::path;

    auto checkedId( std::string_view id ) -> std::string
    {
      if ( id.empty() || id.size() > 128 ||
           id.find_first_not_of( "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRS"
                                 "TUVWXYZ0123456789_-" ) !=
               std::string_view::npos )
      {
        throw std::invalid_argument( "Invalid asset ID: " + std::string{ id } );
      }

      return std::string{ id };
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

    auto sharedMaterialId( const Path& root, const Path& folder,
                           const std::string& reference ) -> std::string
    {
      if ( reference.empty() || reference.back() != '/' )
      {
        throw std::invalid_argument(
            "Material reference must name a directory: " + reference );
      }

      const auto path =
          resolveReference( root, folder, reference ).parent_path();
      const auto id = checkedId( path.filename().string() );

      if ( path != root / "materials" / id )
      {
        throw std::invalid_argument( "Material must be under /materials/: " +
                                     reference );
      }

      return id;
    }

    auto sharedTextureId( const Path& root, const Path& folder,
                          const std::string& reference ) -> std::string
    {
      const auto path = resolveReference( root, folder, reference );
      const auto id = checkedId( path.stem().string() );

      if ( path != root / "textures" / ( id + ".png" ) )
      {
        throw std::invalid_argument( "Texture must be under /textures/: " +
                                     reference );
      }

      return id;
    }

    auto readJson( const Path& path ) -> Json
    {
      std::ifstream input{ path };

      if ( !input )
        throw std::runtime_error( "Cannot read " + path.generic_string() );

      return Json::parse( input );
    }

    auto writeJson( const Path& path, const Json& value ) -> void
    {
      std::ofstream output{ path };
      output << value.dump( 2 ) << '\n';
      output.close();

      if ( !output )
        throw std::runtime_error( "Cannot write " + path.generic_string() );
    }

    auto checkManifest( const Json& json, const std::string& id ) -> void
    {
      if ( json.at( "version" ) != 1 || json.at( "id" ) != id )
        throw std::runtime_error( "Invalid native asset manifest: " + id );
    }

    auto writeU32( std::ostream& out, std::uint32_t value ) -> void
    {
      for ( unsigned shift = 0; shift < 32; shift += 8 )
        out.put( static_cast< char >( ( value >> shift ) & 0xffU ) );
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

    auto writeFloat( std::ostream& out, float value ) -> void
    {
      if ( !std::isfinite( value ) )
        throw std::runtime_error( "Non-finite asset value" );

      writeU32( out, std::bit_cast< std::uint32_t >( value ) );
    }

    auto readFloat( std::istream& in ) -> float
    {
      const auto value = std::bit_cast< float >( readU32( in ) );

      if ( !std::isfinite( value ) )
        throw std::runtime_error( "Non-finite asset value" );

      return value;
    }

    auto writeCount( std::ostream& out, std::size_t count ) -> void
    {
      if ( count > std::numeric_limits< std::uint32_t >::max() )
        throw std::length_error( "Asset exceeds binary format limits" );

      writeU32( out, static_cast< std::uint32_t >( count ) );
    }

    auto readCount( std::istream& in, std::uint32_t limit ) -> std::uint32_t
    {
      const auto count = readU32( in );

      if ( count > limit )
        throw std::length_error( "Native asset count exceeds limit" );

      return count;
    }

    template < std::size_t N >
    auto writeArray( std::ostream& out, const std::array< float, N >& values )
        -> void
    {
      for ( auto value : values ) writeFloat( out, value );
    }

    template < std::size_t N >
    auto readArray( std::istream& in ) -> std::array< float, N >
    {
      std::array< float, N > values{};

      for ( auto& value : values ) value = readFloat( in );

      return values;
    }

    auto writeString( std::ostream& out, const std::string& value ) -> void
    {
      writeCount( out, value.size() );
      out.write( value.data(), static_cast< std::streamsize >( value.size() ) );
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

    auto openRead( const Path& path, std::uint32_t magic ) -> std::ifstream
    {
      std::ifstream in{ path, std::ios::binary };

      if ( !in || readU32( in ) != magic || readU32( in ) != 1 )
      {
        throw std::runtime_error( "Invalid binary asset: " +
                                  path.generic_string() );
      }

      return in;
    }

    auto openWrite( const Path& path, std::uint32_t magic ) -> std::ofstream
    {
      std::ofstream out{ path, std::ios::binary };

      if ( !out )
        throw std::runtime_error( "Cannot write " + path.generic_string() );

      writeU32( out, magic );
      writeU32( out, 1 );

      return out;
    }

    auto finishRead( std::istream& in ) -> void
    {
      if ( in.peek() != std::istream::traits_type::eof() || in.bad() )
        throw std::runtime_error( "Unexpected binary asset data" );
    }

    auto finishWrite( std::ofstream& out ) -> void
    {
      out.close();

      if ( !out )
        throw std::runtime_error( "Binary asset write failed" );
    }

    constexpr std::uint32_t meshMagic{ 0x48534d43 };       // CMSH
    constexpr std::uint32_t boneMagic{ 0x4e424743 };       // CGBN
    constexpr std::uint32_t animationMagic{ 0x4e414743 };  // CGAN

    auto saveMesh( const Path& path, const game::Mesh& mesh ) -> void
    {
      auto out = openWrite( path, meshMagic );
      writeCount( out, mesh.m_vertices.size() );
      writeCount( out, mesh.m_indices.size() );

      for ( const auto& v : mesh.m_vertices )
      {
        for ( auto x :
              { v.m_position.x, v.m_position.y, v.m_position.z, v.m_normal.x,
                v.m_normal.y, v.m_normal.z, v.m_uv.x, v.m_uv.y, v.m_color.x,
                v.m_color.y, v.m_color.z, v.m_color.w } )
        {
          writeFloat( out, x );
        }

        for ( auto joint : v.m_joints ) writeU32( out, joint );
        writeArray( out, v.m_weights );
      }

      for ( auto i : mesh.m_indices )
      {
        if ( i >= mesh.m_vertices.size() )
          throw std::runtime_error( "Invalid mesh index" );

        writeU32( out, i );
      }

      finishWrite( out );
    }

    auto loadMesh( const Path& path ) -> game::Mesh
    {
      auto in = openRead( path, meshMagic );
      const auto vertexCount = readCount( in, 10000000 );
      const auto indexCount = readCount( in, 30000000 );

      if ( std::filesystem::file_size( path ) !=
               16ULL + 80ULL * vertexCount + 4ULL * indexCount ||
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
        v.m_uv = { readFloat( in ), readFloat( in ) };
        v.m_color = { readFloat( in ), readFloat( in ), readFloat( in ),
                      readFloat( in ) };
        for ( auto& joint : v.m_joints ) joint = readU32( in );
        v.m_weights = readArray< 4 >( in );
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

    auto saveBones( const Path& path, const std::vector< game::Bone >& bones ) -> void
    {
      auto out = openWrite( path, boneMagic );
      writeCount( out, bones.size() );

      for ( const auto& bone : bones )
      {
        writeString( out, bone.m_name );
        writeU32( out, std::bit_cast< std::uint32_t >( bone.m_parent ) );
        writeArray( out, bone.m_translation );
        writeArray( out, bone.m_rotation );
        writeArray( out, bone.m_scale );
        writeArray( out, bone.m_inverseBind );
      }

      finishWrite( out );
    }

    auto loadBones( const Path& path ) -> std::vector< game::Bone >
    {
      auto in = openRead( path, boneMagic );
      std::vector< game::Bone > bones( readCount( in, 65536 ) );

      for ( auto& bone : bones )
      {
        bone.m_name = readString( in );
        bone.m_parent = std::bit_cast< std::int32_t >( readU32( in ) );

        if ( bone.m_parent < -1 ||
             ( bone.m_parent >= 0 &&
               static_cast< std::size_t >( bone.m_parent ) >= bones.size() ) )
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

    auto saveAnimations( const Path& path,
                         const std::vector< game::Animation >& animations ) -> void
    {
      auto out = openWrite( path, animationMagic );
      writeCount( out, animations.size() );

      for ( const auto& animation : animations )
      {
        writeString( out, animation.m_name );
        writeCount( out, animation.m_tracks.size() );

        for ( const auto& track : animation.m_tracks )
        {
          writeU32( out, track.m_bone );
          writeU32( out, static_cast< std::uint32_t >( track.m_path ) );
          writeU32( out,
                    static_cast< std::uint32_t >( track.m_interpolation ) );
          writeCount( out, track.m_times.size() );
          for ( auto time : track.m_times ) writeFloat( out, time );
          writeCount( out, track.m_values.size() );
          for ( const auto& value : track.m_values ) writeArray( out, value );
        }
      }

      finishWrite( out );
    }

    auto loadAnimations( const Path& path, std::size_t boneCount )
        -> std::vector< game::Animation >
    {
      auto in = openRead( path, animationMagic );
      std::vector< game::Animation > animations( readCount( in, 4096 ) );

      for ( auto& animation : animations )
      {
        animation.m_name = readString( in );
        animation.m_tracks.resize( readCount( in, 65536 ) );

        for ( auto& track : animation.m_tracks )
        {
          track.m_bone = readU32( in );
          const auto channel = readU32( in );
          const auto interpolation = readU32( in );

          if ( track.m_bone >= boneCount || channel > 2 || interpolation > 2 )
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

    auto textureReference( const std::shared_ptr< const game::Texture >& texture )
        -> Json
    {
      if ( texture )
        return "/textures/" + checkedId( texture->id() ) + ".png";

      return nullptr;
    }

    auto readUvScale( const Json& item, const char* field ) -> glm::vec2
    {
      if ( !item.contains( field ) )
        return glm::vec2{ 1.0F };

      const auto& value = item.at( field );

      if ( !value.is_array() || value.size() != 2 )
        throw std::runtime_error( "Invalid UV scale" );

      const auto scale = value.get< std::array< float, 2 > >();
      if ( !std::isfinite( scale[ 0 ] ) || !std::isfinite( scale[ 1 ] ) ||
           scale[ 0 ] <= 0.0F || scale[ 1 ] <= 0.0F )
        throw std::runtime_error( "Invalid UV scale" );

      return { scale[ 0 ], scale[ 1 ] };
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

    auto writeTextureSampling( Json& item, const char* scaleField,
                               const char* wrapField, glm::vec2 scale,
                               game::TextureWrap wrap ) -> void
    {
      if ( !std::isfinite( scale.x ) || !std::isfinite( scale.y ) ||
           scale.x <= 0.0F || scale.y <= 0.0F )
        throw std::runtime_error( "Invalid UV scale" );

      item[ scaleField ] = { scale.x, scale.y };
      if ( wrap == game::TextureWrap::Repeat )
        item[ wrapField ] = "repeat";
      else if ( wrap == game::TextureWrap::ClampToEdge )
        item[ wrapField ] = "clampToEdge";
      else
        throw std::runtime_error( "Invalid texture wrap" );
    }

    auto materialJson( const game::Material& material ) -> Json
    {
      const auto& data = material.data();
      Json layers = Json::array();

      for ( const auto& layer : data.m_layers )
      {
        layers.push_back(
            { { "colorTexture", textureReference( layer.m_colorTexture ) },
              { "normalTexture", textureReference( layer.m_normalTexture ) },
              { "blendMaskTexture",
                textureReference( layer.m_blendMaskTexture ) },
              { "normalScale", layer.m_normalScale },
              { "blendWeight", layer.m_blendWeight } } );
        auto& item = layers.back();
        writeTextureSampling( item, "surfaceUvScale", "surfaceWrap",
                              layer.m_surfaceUvScale, layer.m_surfaceWrap );
        writeTextureSampling( item, "blendMaskUvScale", "blendMaskWrap",
                              layer.m_blendMaskUvScale, layer.m_blendMaskWrap );
      }

      return { { "version", 1 },
               { "id", material.id() },
               { "color",
                 { data.m_color.x, data.m_color.y, data.m_color.z,
                   data.m_color.w } },
               { "layers", layers },
               { "alphaMode", static_cast< unsigned >( data.m_alphaMode ) },
               { "alphaCutoff", data.m_alphaCutoff },
               { "specularStrength", data.m_specularStrength },
               { "roughness", data.m_roughness } };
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

  AssetSerializer::AssetSerializer( std::filesystem::path rootDirectory )
      : m_rootDirectory{ std::move( rootDirectory ) }
  {
  }

  auto AssetSerializer::hasModel( std::string_view id ) const -> bool
  {
    return std::filesystem::exists( m_rootDirectory / "models" / checkedId( id ) /
                                    "model.json" );
  }

  auto AssetSerializer::hasMaterial( std::string_view id ) const -> bool
  {
    return std::filesystem::exists( m_rootDirectory / "materials" / checkedId( id ) /
                                    "material.json" );
  }

  auto AssetSerializer::hasTexture( std::string_view id ) const -> bool
  {
    return std::filesystem::exists( m_rootDirectory / "textures" /
                                    ( checkedId( id ) + ".png" ) );
  }

  auto AssetSerializer::loadTexture( std::string_view id ) const
      -> game::Texture::Data
  {
    const auto key = checkedId( id );

    return readPng( m_rootDirectory / "textures" / ( key + ".png" ) );
  }

  auto AssetSerializer::saveTexture( const game::Texture& texture ) const -> void
  {
    const auto key = checkedId( texture.id() );
    const auto folder = m_rootDirectory / "textures";
    const auto path = folder / ( key + ".png" );

    if ( std::filesystem::exists( path ) )
    {
      const auto existing = readPng( path );
      if ( existing.m_width != texture.width() ||
           existing.m_height != texture.height() ||
           existing.m_pixels != texture.pixels() )
      {
        throw std::runtime_error( "Texture ID conflict: " + key );
      }

      return;
    }

    std::filesystem::create_directories( folder );

    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = texture.width();
    image.height = texture.height();
    image.format = PNG_FORMAT_RGBA;
    const auto name = path.string();
    const auto result = png_image_write_to_file(
        &image, name.c_str(), 0, texture.pixels().data(), 0, nullptr );
    png_image_free( &image );

    if ( result == 0 )
      throw std::runtime_error( "Cannot write PNG: " + name );
  }

  auto AssetSerializer::loadMaterial(
      std::string_view id, game::AssetManagerInterface& assets ) const
      -> game::Material::Data
  {
    const auto key = checkedId( id );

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
      auto& layer = material.m_layers.emplace_back();
      const auto loadReference =
          [ this, &assets, &item,
            &folder ]( const char* field ) -> std::shared_ptr< const game::Texture >
      {
        const auto& reference = item.at( field );
        return reference.is_null() ? nullptr
                                   : assets.loadTexture( sharedTextureId(
                                         m_rootDirectory, folder,
                                         reference.get< std::string >() ) );
      };

      layer.m_colorTexture = loadReference( "colorTexture" );
      layer.m_normalTexture = loadReference( "normalTexture" );
      layer.m_blendMaskTexture = loadReference( "blendMaskTexture" );
      layer.m_surfaceUvScale = readUvScale( item, "surfaceUvScale" );
      layer.m_surfaceWrap = readTextureWrap( item, "surfaceWrap" );
      layer.m_blendMaskUvScale = readUvScale( item, "blendMaskUvScale" );
      layer.m_blendMaskWrap = readTextureWrap( item, "blendMaskWrap" );
      layer.m_normalScale = item.at( "normalScale" ).get< float >();
      layer.m_blendWeight = item.at( "blendWeight" ).get< float >();
    }

    return material;
  }

  auto AssetSerializer::saveMaterial( const game::Material& material ) const -> void
  {
    const auto key = checkedId( material.id() );
    const auto folder = m_rootDirectory / "materials" / key;
    const auto path = folder / "material.json";
    const auto json = materialJson( material );
    const auto exists = std::filesystem::exists( path );

    if ( exists )
    {
      auto existing = readJson( path );
      for ( auto& item : existing.at( "layers" ) )
      {
        const auto scale = readUvScale( item, "surfaceUvScale" );
        const auto wrap = readTextureWrap( item, "surfaceWrap" );
        const auto maskScale = readUvScale( item, "blendMaskUvScale" );
        const auto maskWrap = readTextureWrap( item, "blendMaskWrap" );
        writeTextureSampling( item, "surfaceUvScale", "surfaceWrap", scale,
                              wrap );
        writeTextureSampling( item, "blendMaskUvScale", "blendMaskWrap",
                              maskScale, maskWrap );
      }

      if ( existing != json )
        throw std::runtime_error( "Material ID conflict: " + key );
    }

    for ( const auto& layer : material.data().m_layers )
    {
      for ( const auto& texture : { layer.m_colorTexture, layer.m_normalTexture,
                                    layer.m_blendMaskTexture } )
      {
        if ( texture )
          saveTexture( *texture );
      }
    }

    if ( !exists )
    {
      std::filesystem::create_directories( folder );
      writeJson( path, json );
    }
  }

  auto AssetSerializer::loadModel(
      std::string_view id, game::AssetManagerInterface& assets ) const
      -> game::Model::Data
  {
    const auto key = checkedId( id );
    const auto folder = m_rootDirectory / "models" / key;
    const auto json = readJson( folder / "model.json" );
    checkManifest( json, key );

    game::Model::Data model;

    if ( !json.at( "bones" ).is_null() )
    {
      model.m_bones = loadBones( resolveReference(
          m_rootDirectory, folder, json.at( "bones" ).get< std::string >() ) );
    }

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
      auto material = assets.loadMaterial(
          sharedMaterialId( m_rootDirectory, folder,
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

      for ( const auto& vertex : part.mesh()->m_vertices )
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

    for ( const auto& item : json.at( "collisionShapes" ) )
    {
      auto& shape = model.m_collisionShapes.emplace_back();
      const auto offset = item.at( "offset" ).get< std::array< float, 3 > >();
      const auto extent =
          item.at( "halfExtent" ).get< std::array< float, 3 > >();
      const auto rotation =
          item.at( "rotation" ).get< std::array< float, 3 > >();
      shape.m_offset = { offset[ 0 ], offset[ 1 ], offset[ 2 ] };
      shape.m_halfExtent = { extent[ 0 ], extent[ 1 ], extent[ 2 ] };
      shape.m_rotation = { rotation[ 0 ], rotation[ 1 ], rotation[ 2 ] };
    }

    return model;
  }

  auto AssetSerializer::saveModel( const game::Model& model ) const -> void
  {
    const auto key = checkedId( model.id() );
    const auto folder = m_rootDirectory / "models" / key;

    if ( std::filesystem::exists( folder / "model.json" ) )
      throw std::runtime_error( "Model ID already exists: " + key );

    Json parts = Json::array();
    Json collisions = Json::array();

    for ( const auto& part : model.data().m_parts )
    {
      if ( !part.material() )
        throw std::runtime_error( "Model part requires a material: " + key );

      saveMaterial( *part.material() );
    }

    std::filesystem::create_directories( folder / "meshes" );

    for ( const auto& part : model.data().m_parts )
    {
      const auto name = "mesh_" + std::to_string( parts.size() );
      saveMesh( folder / "meshes" / ( name + ".bin" ), *part.mesh() );
      const auto material =
          "/materials/" + checkedId( part.material()->id() ) + "/";
      parts.push_back( { { "mesh", "meshes/" + name + ".bin" },
                         { "material", material },
                         { "boneIndex", part.boneIndex() } } );
    }

    if ( !model.data().m_bones.empty() )
      saveBones( folder / "bones.bin", model.data().m_bones );
    if ( !model.data().m_animations.empty() )
      saveAnimations( folder / "animations.bin", model.data().m_animations );

    for ( const auto& shape : model.data().m_collisionShapes )
    {
      collisions.push_back(
          { { "offset",
              { shape.m_offset.x, shape.m_offset.y, shape.m_offset.z } },
            { "halfExtent",
              { shape.m_halfExtent.x, shape.m_halfExtent.y,
                shape.m_halfExtent.z } },
            { "rotation",
              { shape.m_rotation.x, shape.m_rotation.y,
                shape.m_rotation.z } } } );
    }

    writeJson( folder / "model.json",
               { { "version", 1 },
                 { "id", key },
                 { "parts", parts },
                 { "bones", model.data().m_bones.empty() ? Json( nullptr )
                                                  : Json( "bones.bin" ) },
                 { "animations", model.data().m_animations.empty()
                                     ? Json( nullptr )
                                     : Json( "animations.bin" ) },
                 { "collisionShapes", collisions } } );
  }
}  // namespace engine::tools
