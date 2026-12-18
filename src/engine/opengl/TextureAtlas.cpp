#include "engine/opengl/TextureAtlas.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "engine/TextureStore.h"

namespace engine
{
namespace
{
constexpr int textureSize = 512;
constexpr int layers = 64;

auto flippedPixels( const Texture& texture ) -> std::vector<std::uint8_t>
{
  std::vector<std::uint8_t> pixels;
  pixels.reserve( texture.pixels().size() );
  const auto row = texture.width() * 4U;
  for ( std::size_t y = texture.height(); y > 0; --y )
    for ( std::size_t x = 0; x < row; ++x )
      pixels.push_back( texture.pixels().at( ( y - 1U ) * row + x ) );
  return pixels;
}

auto setArrayParameters( bool mipmapped ) -> void
{
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER,
                   mipmapped ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR );
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S,
                   mipmapped ? GL_REPEAT : GL_CLAMP_TO_EDGE );
  glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T,
                   mipmapped ? GL_REPEAT : GL_CLAMP_TO_EDGE );
}

}  // namespace

auto TextureAtlas::initialize() -> void
{
  // A complete neutral array keeps unused sampler bindings valid in WebGL.
  glGenTextures( 1, &m_fallbackTexture );
  constexpr std::array<std::uint8_t, 4> white{ 255, 255, 255, 255 };
  bindForUpload( m_fallbackTexture );
  glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, 1, 1, 1 );
  glTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, 1, 1, 1,
                   GL_RGBA, GL_UNSIGNED_BYTE, white.data() );
  setArrayParameters( false );
  for ( const auto unit : { GL_TEXTURE1, GL_TEXTURE3, GL_TEXTURE4, GL_TEXTURE5,
                           GL_TEXTURE6, GL_TEXTURE7, GL_TEXTURE8, GL_TEXTURE9,
                           GL_TEXTURE10 } )
  {
    bind( static_cast<GLenum>( unit ), m_fallbackTexture );
  }
}

auto TextureAtlas::bind( GLenum unit, GLuint handle ) -> void
{
  const auto slot = static_cast<std::size_t>( unit - GL_TEXTURE0 );
  const auto actual = handle ? handle : m_fallbackTexture;
  if ( m_bound.at( slot ) == actual ) return;
  glActiveTexture( unit );
  glBindTexture( GL_TEXTURE_2D_ARRAY, actual );
  m_bound.at( slot ) = actual;
  ++m_binds;
}

auto TextureAtlas::bindForUpload( GLuint handle ) -> void
{
  // Uploads always address unit zero, including when its binding is unchanged.
  glActiveTexture( GL_TEXTURE0 );
  if ( m_bound.at( 0 ) == handle ) return;
  glBindTexture( GL_TEXTURE_2D_ARRAY, handle );
  m_bound.at( 0 ) = handle;
  ++m_binds;
}

auto TextureAtlas::resolve( TextureID id ) -> Region
{
  if ( id == 0 ) return {};
  if ( id < m_gpuTextures.size() && m_gpuTextures.at( id ).handle )
    return m_gpuTextures.at( id );
  const auto texture = m_textureStore.get( id );
  if ( !texture ) return {};
  GLint limit{};
  glGetIntegerv( GL_MAX_TEXTURE_SIZE, &limit );
  if ( std::cmp_greater( texture->width(), limit ) ||
       std::cmp_greater( texture->height(), limit ) )
    return {};
  const auto w = static_cast<int>( texture->width() );
  const auto h = static_cast<int>( texture->height() );
  const auto pixels = flippedPixels( *texture );
  Region result;
  if ( !m_tiles )
  {
    GLint available{};
    glGetIntegerv( GL_MAX_ARRAY_TEXTURE_LAYERS, &available );
    if ( available < layers ) return {};
    glGenTextures( 1, &m_tiles );
    bindForUpload( m_tiles );
    glTexStorage3D( GL_TEXTURE_2D_ARRAY, 10, GL_RGBA8, textureSize, textureSize,
                    layers );
    setArrayParameters( true );
    if ( glGetError() != GL_NO_ERROR )
    {
      glDeleteTextures( 1, &m_tiles );
      m_bound.at( 0 ) = 0;
      m_tiles = 0;
      return {};
    }
  }
  if ( w == textureSize && h == textureSize && m_nextLayer < layers )
  {
    bindForUpload( m_tiles );
    glTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, 0, 0, m_nextLayer, w, h, 1,
                     GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
    if ( glGetError() != GL_NO_ERROR ) return {};
    result = {
        .handle = m_tiles, .layer = m_nextLayer++, .region = { 0, 0, 1, 1 } };
    m_dirty = true;
  }
  else
  {
    // One texel of separation and center-to-center addressing isolate bilinear
    // samples.
    const auto width = std::max( textureSize, w ),
               height = std::max( textureSize, h );
    TexturePage* page = nullptr;
    for ( auto& candidate : m_texturePages )
    {
      if ( candidate.width != width || candidate.height != height ) continue;
      if ( candidate.x + w > width &&
           candidate.y + candidate.row + 1 + h <= height )
      {
        candidate.y += candidate.row + 1;
        candidate.x = 0;
        candidate.row = 0;
      }
      if ( candidate.x + w <= width && candidate.y + h <= height )
      {
        page = &candidate;
        break;
      }
    }
    if ( !page )
    {
      TexturePage item{ .handle = 0, .width = width, .height = height };
      if ( width == textureSize && height == textureSize &&
           m_nextLayer < layers )
      {
        item.handle = m_tiles;
        item.layer = m_nextLayer++;
      }
      else
      {
        glGenTextures( 1, &item.handle );
        bindForUpload( item.handle );
        glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, width, height, 1 );
        setArrayParameters( false );
        if ( glGetError() != GL_NO_ERROR )
        {
          glDeleteTextures( 1, &item.handle );
          m_bound.at( 0 ) = 0;
          return {};
        }
      }
      page = &m_texturePages.emplace_back( item );
    }
    bindForUpload( page->handle );
    glTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, page->x, page->y, page->layer, w,
                     h, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
    if ( glGetError() != GL_NO_ERROR ) return {};
    const auto x = static_cast<float>( width ),
               y = static_cast<float>( height );
    result = { .handle = page->handle,
               .layer = page->layer,
               .region = { ( static_cast<float>( page->x ) + .5F ) / x,
                           ( static_cast<float>( page->y ) + .5F ) / y,
                           static_cast<float>( w - 1 ) / x,
                           static_cast<float>( h - 1 ) / y } };
    page->x += w + 1;
    page->row = std::max( page->row, h );
  }
  if ( id >= m_gpuTextures.size() ) m_gpuTextures.resize( id + 1 );
  m_gpuTextures.at( id ) = result;
  ++m_textureUploads;
  return result;
}
auto TextureAtlas::generateMipmaps() -> void
{
  if ( !m_dirty ) return;
  bindForUpload( m_tiles );
  glGenerateMipmap( GL_TEXTURE_2D_ARRAY );
  m_dirty = false;
}

auto TextureAtlas::terminate() -> void
{
  for ( const auto& page : m_texturePages )
    if ( page.handle != m_tiles ) glDeleteTextures( 1, &page.handle );
  m_texturePages.clear();
  m_gpuTextures.clear();
  glDeleteTextures( 1, &m_tiles );
  glDeleteTextures( 1, &m_fallbackTexture );
  m_fallbackTexture = 0;
  m_tiles = 0;
  m_nextLayer = 0;
  m_dirty = false;
  m_textureUploads = 0;
  m_binds = 0;
  m_bound = {};
}
}  // namespace engine
