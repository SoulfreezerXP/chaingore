#include "engine/TextureStore.h"

#include <png.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace engine
{
auto TextureStore::find( const std::string& key ) const -> TextureRef
{
  const auto found = m_ids.find( key );
  return found == m_ids.end() ? TextureRef{} : get( found->second );
}
auto TextureStore::get( TextureID id ) const -> TextureRef
{
  if ( id == 0 || id > m_textures.size() ) return {};
  return m_textures.at( id - 1U );
}
auto TextureStore::add( std::string name, std::size_t width, std::size_t height,
                        std::vector<std::uint8_t> pixels ) -> TextureRef
{
  const auto found = m_ids.find( name );
  if ( found != m_ids.end() ) return get( found->second );
  if ( width == 0 || height == 0 ||
       width > std::numeric_limits<std::size_t>::max() / height / 4U ||
       pixels.size() != width * height * 4U )
    return {};
  const auto id = m_textures.size() + 1U;
  auto texture = std::make_shared<const Texture>(
      Texture{ .id = id,
               .name = std::move( name ),
               .width = width,
               .height = height,
               .pixels = std::move( pixels ) } );
  m_ids.emplace( texture->name, id );
  m_textures.push_back( texture );
  return texture;
}
auto TextureStore::loadPNG( const std::string& path ) -> TextureRef
{
  const auto key =
      std::filesystem::path{ path }.lexically_normal().generic_string();
  const auto found = m_ids.find( key );
  if ( found != m_ids.end() ) return get( found->second );
  std::ifstream input( key, std::ios::binary | std::ios::ate );
  const auto length = static_cast<std::streamoff>( input.tellg() );
  if ( length <= 0 || length > 128LL * 1024 * 1024 )
  {
    std::cerr << "Invalid PNG file: " << key << '\n';
    return {};
  }
  std::vector<std::uint8_t> bytes( static_cast<std::size_t>( length ) );
  input.seekg( 0 );
  if ( !input.read( reinterpret_cast<char*>( bytes.data() ),
                    static_cast<std::streamsize>( length ) ) )
    return {};
  return decodePNG( key, bytes );
}
auto TextureStore::decodePNG( const std::string& key,
                              std::span<const std::uint8_t> bytes )
    -> TextureRef
{
  if ( auto cached = find( key ) ) return cached;
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  if ( bytes.empty() ||
       png_image_begin_read_from_memory( &image, bytes.data(), bytes.size() ) ==
           0 ||
       image.width == 0 || image.height == 0 || image.width > 16384U ||
       image.height > 16384U || image.width > 67108864U / image.height )
  {
    png_image_free( &image );
    std::cerr << "Invalid PNG dimensions or encoding: " << key << '\n';
    return {};
  }
  image.format = PNG_FORMAT_RGBA;
  const std::size_t width = image.width;
  const std::size_t height = image.height;
  std::vector<std::uint8_t> pixels( PNG_IMAGE_SIZE( image ) );
  const auto success =
      png_image_finish_read( &image, nullptr, pixels.data(), 0, nullptr );
  png_image_free( &image );
  if ( success == 0 ) return {};
  return add( key, width, height, std::move( pixels ) );
}
auto TextureStore::loadShared( const std::string& directory ) -> bool
{
  std::error_code error;
  std::vector<std::string> paths;
  std::filesystem::directory_iterator iterator{ directory, error };
  const std::filesystem::directory_iterator end;
  while ( !error && iterator != end )
  {
    const auto& entry = *iterator;
    if ( entry.path().extension() == ".png" && entry.is_regular_file( error ) )
      paths.push_back( entry.path().generic_string() );
    if ( error ) break;
    iterator.increment( error );
  }
  if ( error ) return false;
  std::ranges::sort( paths );
  for ( const auto& path : paths )
    if ( !loadPNG( path ) ) return false;
  return true;
}
}  // namespace engine
