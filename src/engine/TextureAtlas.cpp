#include "engine/TextureAtlas.h"

#include <GLES3/gl3.h>
#include <png.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <span>
#include <string>
#include <vector>

#include "engine/RenderQueue.h"

namespace engine
{
namespace
{
struct ImageData
{
  GLsizei width{};
  GLsizei height{};
  std::vector<std::uint8_t> pixels;
};

auto loadImage( const std::string& path, ImageData& result ) -> bool
{
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  if ( png_image_begin_read_from_file( &image, path.c_str() ) == 0 )
  {
    std::cerr << "Cannot open image: " << path << '\n';
    return false;
  }

  image.format = PNG_FORMAT_RGBA;
  result.width = static_cast<GLsizei>( image.width );
  result.height = static_cast<GLsizei>( image.height );
  result.pixels.resize( PNG_IMAGE_SIZE( image ) );
  const auto success = png_image_finish_read(
      &image, nullptr, result.pixels.data(), 0, nullptr );
  png_image_free( &image );
  return success != 0;
}
}  // namespace

TextureAtlas::~TextureAtlas()
{
  clear();
}

auto TextureAtlas::prepareResources( std::span<const FrameID> frameIds ) -> bool
{
  clear();
  std::map<std::string, std::size_t> imageLayers;
  std::vector<ImageData> images;
  GLsizei width = 0;
  GLsizei height = 0;

  for ( const auto frameId : frameIds )
  {
    const std::string key{ frameId };
    const auto separator = key.find( '.' );
    if ( separator == std::string::npos )
    {
      return false;
    }

    const auto directory =
        "assets/objects/" + key.substr( 0, separator ) + "/opengl/";
    std::ifstream input{ directory + "textures.json" };
    const auto metadata = nlohmann::json::parse( input, nullptr, false );
    if ( !metadata.is_object() || !metadata.contains( key ) )
    {
      std::cerr << "Missing texture definition: " << key << '\n';
      return false;
    }

    const auto& definition = metadata.at( key );
    const auto path = directory + definition.at( "file" ).get<std::string>();
    const auto region = definition.at( "region" ).get<std::array<int, 4>>();
    const auto [ entry, inserted ] =
        imageLayers.try_emplace( path, images.size() );

    if ( inserted )
    {
      auto& image = images.emplace_back();
      if ( !loadImage( path, image ) )
      {
        return false;
      }
      width = std::max( width, image.width );
      height = std::max( height, image.height );
    }

    const auto& image = images[ entry->second ];
    if ( region[ 0 ] < 0 || region[ 1 ] < 0 || region[ 2 ] <= 0 ||
         region[ 3 ] <= 0 || region[ 2 ] > image.width - region[ 0 ] ||
         region[ 3 ] > image.height - region[ 1 ] )
    {
      std::cerr << "Invalid texture region: " << key << '\n';
      return false;
    }

    m_frames.emplace(
        key, FrameTextures{
                 .spriteTexture = {
                     .layer = static_cast<GLint>( entry->second ),
                     .region = glm::vec4{ region[ 0 ], region[ 1 ], region[ 2 ],
                                          region[ 3 ] } } } );
  }

  if ( images.empty() )
  {
    return true;
  }

  GLint maxSize = 0;
  GLint maxLayers = 0;
  glGetIntegerv( GL_MAX_TEXTURE_SIZE, &maxSize );
  glGetIntegerv( GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers );
  if ( width > maxSize || height > maxSize ||
       images.size() > static_cast<std::size_t>( maxLayers ) )
  {
    return false;
  }

  glGenTextures( 1, &m_textureArray );
  glBindTexture( GL_TEXTURE_2D_ARRAY, m_textureArray );
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
  glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, width, height,
                  static_cast<GLsizei>( images.size() ) );

  GLint layer = 0;
  for ( const auto& image : images )
  {
    glTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, 0, 0, layer, image.width,
                     image.height, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                     image.pixels.data() );
    ++layer;
  }

  for ( auto& [ key, frame ] : m_frames )
  {
    frame.spriteTexture.textureId = m_textureArray;
    frame.spriteTexture.region /= glm::vec4{ width, height, width, height };
  }

  return glGetError() == GL_NO_ERROR;
}

auto TextureAtlas::getFrameTextures( FrameID frameId ) const
    -> const FrameTextures*
{
  const auto entry = m_frames.find( frameId );
  return entry == m_frames.end() ? nullptr : &entry->second;
}

auto TextureAtlas::clear() -> void
{
  if ( m_textureArray != 0 )
  {
    glDeleteTextures( 1, &m_textureArray );
    m_textureArray = 0;
  }
  m_frames.clear();
}
}  // namespace engine
