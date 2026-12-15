#include "engine/OpenGLRenderer.h"

#include <GLES3/gl3.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <span>

#include "engine/RenderQueue.h"

namespace engine
{
namespace
{
constexpr auto kVertexShader = R"(#version 300 es
layout(location = 0) in vec4 iRect;
layout(location = 1) in vec2 iRotationLayer;
layout(location = 2) in vec4 iRegion;
layout(location = 3) in vec2 aCorner;
uniform vec2 uViewport;
out vec3 vTexture;

void main()
{
    vec2 corner = aCorner;
    float c = cos(iRotationLayer.x);
    float s = sin(iRotationLayer.x);
    vec2 local = (corner - 0.5) * iRect.zw;
    vec2 pixel = iRect.xy + iRect.zw * 0.5 + mat2(c, s, -s, c) * local;
    vec2 clip = pixel / uViewport * 2.0 - 1.0;
    gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
    vTexture = vec3(iRegion.xy + corner * iRegion.zw, iRotationLayer.y);
}
)";

constexpr auto kFragmentShader = R"(#version 300 es
precision highp float;
uniform highp sampler2DArray uTexture;
uniform int uAlphaMode;
in vec3 vTexture;
out vec4 outColor;

void main()
{
    vec4 color = texture(uTexture, vTexture);
    if (uAlphaMode == 1 && color.a < 0.5)
        discard;
    outColor = color;
}
)";

auto compileShader( GLenum type, const char* source ) -> GLuint
{
  const auto shader = glCreateShader( type );
  glShaderSource( shader, 1, &source, nullptr );
  glCompileShader( shader );
  GLint success = 0;
  glGetShaderiv( shader, GL_COMPILE_STATUS, &success );
  if ( success == GL_FALSE )
  {
    std::array<GLchar, 512> log{};
    glGetShaderInfoLog( shader, static_cast<GLsizei>( log.size() ), nullptr,
                        log.data() );
    std::cerr << log.data() << '\n';
    glDeleteShader( shader );
    return 0;
  }
  return shader;
}
}  // namespace

OpenGLRenderer::~OpenGLRenderer()
{
  terminate();
}

auto OpenGLRenderer::initialize() -> bool
{
  const auto vertex = compileShader( GL_VERTEX_SHADER, kVertexShader );
  const auto fragment = compileShader( GL_FRAGMENT_SHADER, kFragmentShader );
  if ( vertex == 0 || fragment == 0 )
  {
    glDeleteShader( vertex );
    glDeleteShader( fragment );
    return false;
  }

  m_program = glCreateProgram();
  glAttachShader( m_program, vertex );
  glAttachShader( m_program, fragment );
  glLinkProgram( m_program );
  glDeleteShader( vertex );
  glDeleteShader( fragment );

  GLint success = 0;
  glGetProgramiv( m_program, GL_LINK_STATUS, &success );
  if ( success == GL_FALSE )
  {
    std::array<GLchar, 512> log{};
    glGetProgramInfoLog( m_program, static_cast<GLsizei>( log.size() ), nullptr,
                         log.data() );
    std::cerr << log.data() << '\n';
    return false;
  }

  glGenVertexArrays( 1, &m_vertexArray );
  glBindVertexArray( m_vertexArray );
  glGenBuffers( static_cast<GLsizei>( m_buffers.size() ), m_buffers.data() );
  for ( GLuint index = 0; index < 3; ++index )
  {
    glBindBuffer( GL_ARRAY_BUFFER, m_buffers[ index ] );
    glEnableVertexAttribArray( index );
    glVertexAttribPointer( index, index == 1 ? 2 : 4, GL_FLOAT, GL_FALSE, 0,
                           nullptr );
    glVertexAttribDivisor( index, 1 );
  }

  constexpr std::array corners{ 0.0F, 0.0F, 1.0F, 0.0F,
                                0.0F, 1.0F, 1.0F, 1.0F };
  glBindBuffer( GL_ARRAY_BUFFER, m_buffers[ 3 ] );
  glBufferData( GL_ARRAY_BUFFER, sizeof( corners ), corners.data(),
                GL_STATIC_DRAW );
  glEnableVertexAttribArray( 3 );
  glVertexAttribPointer( 3, 2, GL_FLOAT, GL_FALSE, 0, nullptr );
  glVertexAttribDivisor( 3, 0 );

  glUseProgram( m_program );
  glUniform1i( glGetUniformLocation( m_program, "uTexture" ), 0 );
  m_alphaMode = glGetUniformLocation( m_program, "uAlphaMode" );
  std::array<GLint, 4> viewport{};
  glGetIntegerv( GL_VIEWPORT, viewport.data() );
  glUniform2f( glGetUniformLocation( m_program, "uViewport" ),
               static_cast<float>( viewport[ 2 ] ),
               static_cast<float>( viewport[ 3 ] ) );
  glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
  glClearColor( 0.09F, 0.12F, 0.10F, 1.0F );
  return glGetError() == GL_NO_ERROR;
}

auto OpenGLRenderer::prepareResources( std::span<const FrameID> frameIds )
    -> bool
{
  return m_textureAtlas.prepareResources( frameIds );
}

auto OpenGLRenderer::drawInstances( GLuint textureId, RenderType type ) -> void
{
  if ( m_rects.empty() )
  {
    return;
  }

  if ( type == RenderType::Translucent )
  {
    glEnable( GL_BLEND );
  }
  else
  {
    glDisable( GL_BLEND );
  }

  glUniform1i( m_alphaMode, static_cast<GLint>( type ) );
  glActiveTexture( GL_TEXTURE0 );
  glBindTexture( GL_TEXTURE_2D_ARRAY, textureId );
  glBindBuffer( GL_ARRAY_BUFFER, m_buffers[ 0 ] );
  glBufferData(
      GL_ARRAY_BUFFER,
      static_cast<GLsizeiptr>( m_rects.size() * sizeof( m_rects.front() ) ),
      m_rects.data(), GL_STREAM_DRAW );
  glBindBuffer( GL_ARRAY_BUFFER, m_buffers[ 1 ] );
  glBufferData( GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>( m_rotationLayers.size() *
                                         sizeof( m_rotationLayers.front() ) ),
                m_rotationLayers.data(), GL_STREAM_DRAW );
  glBindBuffer( GL_ARRAY_BUFFER, m_buffers[ 2 ] );
  glBufferData(
      GL_ARRAY_BUFFER,
      static_cast<GLsizeiptr>( m_regions.size() * sizeof( m_regions.front() ) ),
      m_regions.data(), GL_STREAM_DRAW );
  glDrawArraysInstanced( GL_TRIANGLE_STRIP, 0, 4,
                         static_cast<GLsizei>( m_rects.size() ) );
  m_rects.clear();
  m_rotationLayers.clear();
  m_regions.clear();
}

auto OpenGLRenderer::render( const RenderQueue& renderQueue ) -> void
{
  glClear( GL_COLOR_BUFFER_BIT );
  glUseProgram( m_program );
  glBindVertexArray( m_vertexArray );
  constexpr std::array layers{ RenderLayerID::World, RenderLayerID::Overlay };
  for ( const auto layer : layers )
  {
    GLuint textureId = 0;
    auto type = RenderType::Opaque;
    for ( const auto& quad : renderQueue.getQuads( layer ) )
    {
      const auto* frame = m_textureAtlas.getFrameTextures( quad.frameId );
      if ( frame == nullptr )
      {
        continue;
      }

      const auto& texture = frame->spriteTexture;
      if ( textureId != texture.textureId || type != quad.renderType )
      {
        drawInstances( textureId, type );
        textureId = texture.textureId;
        type = quad.renderType;
      }

      m_rects.emplace_back( static_cast<float>( std::round( quad.position.x ) ),
                            static_cast<float>( std::round( quad.position.y ) ),
                            static_cast<float>( quad.width ),
                            static_cast<float>( quad.height ) );
      m_rotationLayers.emplace_back( static_cast<float>( quad.rotation ),
                                     static_cast<float>( texture.layer ) );
      m_regions.push_back( texture.region );
    }
    drawInstances( textureId, type );
  }
}

auto OpenGLRenderer::terminate() -> void
{
  m_textureAtlas.clear();
  if ( m_vertexArray != 0 )
  {
    glDeleteBuffers( static_cast<GLsizei>( m_buffers.size() ),
                     m_buffers.data() );
    glDeleteVertexArrays( 1, &m_vertexArray );
    m_vertexArray = 0;
    m_buffers.fill( 0 );
  }
  if ( m_program != 0 )
  {
    glDeleteProgram( m_program );
    m_program = 0;
  }
}
}  // namespace engine
