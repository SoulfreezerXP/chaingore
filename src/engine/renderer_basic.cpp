#include "engine/renderer_basic.h"

#include <GLES3/gl3.h>
#include <emscripten/em_types.h>
#include <emscripten/html5.h>
#include <emscripten/html5_webgl.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "engine/box.h"
#include "engine/camera.h"
#include "engine/decal.h"
#include "engine/light.h"
#include "engine/material.h"
#include "engine/mesh.h"
#include "engine/model.h"
#include "engine/model_creator.h"
#include "engine/model_entity.h"
#include "engine/particle_batch.h"
#include "engine/rectangle.h"
#include "engine/performance_metrics.h"
#include "engine/renderer.h"
#include "engine/sprite.h"
#include "engine/text.h"
#include "engine/texture.h"

namespace engine
{
  RendererBasic::RendererBasic()
  {
    try
    {
      initialize();
    }
    catch ( ... )
    {
      release();

      throw;
    }
  }

  RendererBasic::~RendererBasic()
  {
    release();
  }

  auto RendererBasic::compile( GLenum type, const char* source ) -> GLuint
  {
    const auto shader = glCreateShader( type );
    glShaderSource( shader, 1, &source, nullptr );
    glCompileShader( shader );

    GLint compiled{};
    glGetShaderiv( shader, GL_COMPILE_STATUS, &compiled );

    if ( compiled == GL_FALSE )
    {
      std::array< char, 4096 > log{};
      glGetShaderInfoLog( shader, static_cast< GLsizei >( log.size() ),
                          nullptr, log.data() );
      glDeleteShader( shader );

      throw std::runtime_error( log.data() );
    }

    return shader;
  }

  auto RendererBasic::initialize() -> void
  {
    EmscriptenWebGLContextAttributes attributes{};
    emscripten_webgl_init_context_attributes( &attributes );
    attributes.majorVersion = 2;
    attributes.minorVersion = 0;
    attributes.alpha = false;
    attributes.depth = true;

    m_context = emscripten_webgl_create_context( "#canvas", &attributes );

    if ( m_context <= 0 ||
         emscripten_webgl_make_context_current( m_context ) !=
             EMSCRIPTEN_RESULT_SUCCESS )
      throw std::runtime_error( "Cannot initialize WebGL2" );

    constexpr auto* vertex = R"glsl(#version 300 es
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 color;
uniform mat4 uMatrix;
uniform mat4 uModel;
out vec3 worldPosition;
out vec3 worldNormal;
out vec2 texcoord;
out vec4 vertexColor;
void main()
{
  gl_Position = uMatrix * vec4(position, 1.0);
  worldPosition = (uModel * vec4(position, 1.0)).xyz;
  worldNormal = mat3(uModel) * normal;
  texcoord = uv;
  vertexColor = color;
}
)glsl";

    constexpr auto* fragment = R"glsl(#version 300 es
precision highp float;
in vec3 worldPosition;
in vec3 worldNormal;
in vec2 texcoord;
in vec4 vertexColor;
uniform sampler2D uBase;
uniform sampler2D uOverlay;
uniform sampler2D uMask;
uniform vec2 uBaseScale;
uniform vec2 uOverlayScale;
uniform vec2 uMaskScale;
uniform float uBlend;
uniform vec4 uColor;
uniform float uCutoff;
uniform vec3 uAmbientLight;
uniform vec3 uLightPosition;
uniform vec3 uLightColor;
uniform float uLightRadius;
uniform bool uScreen;
out vec4 result;
void main()
{
  vec4 surface = mix(texture(uBase, texcoord * uBaseScale),
                     texture(uOverlay, texcoord * uOverlayScale),
                     clamp(texture(uMask, texcoord * uMaskScale).r * uBlend, 0.0, 1.0));
  surface *= uColor * vertexColor;
  if (surface.a < uCutoff) discard;
  if (uScreen) { result = surface; return; }
  vec3 n = normalize(worldNormal);
  vec3 light = uAmbientLight;
  vec3 toLight = uLightPosition - worldPosition;
  float distanceToLight = length(toLight);
  if (uLightRadius > 0.0 && distanceToLight > 0.0001)
  {
    float attenuation = max(1.0 - distanceToLight / uLightRadius, 0.0);
    light += uLightColor * max(dot(n, toLight / distanceToLight), 0.0) * attenuation;
  }
  result = vec4(surface.rgb * light, surface.a);
}
)glsl";

    const auto vs = compile( GL_VERTEX_SHADER, vertex );
    GLuint fs{};

    try
    {
      fs = compile( GL_FRAGMENT_SHADER, fragment );
    }
    catch ( ... )
    {
      glDeleteShader( vs );

      throw;
    }

    m_program = glCreateProgram();
    glAttachShader( m_program, vs );
    glAttachShader( m_program, fs );
    glLinkProgram( m_program );
    glDeleteShader( vs );
    glDeleteShader( fs );

    GLint linked{};
    glGetProgramiv( m_program, GL_LINK_STATUS, &linked );

    if ( linked == GL_FALSE )
    {
      std::array< char, 4096 > log{};
      glGetProgramInfoLog( m_program, static_cast< GLsizei >( log.size() ),
                           nullptr, log.data() );

      throw std::runtime_error( log.data() );
    }

    glGenTextures( 1, &m_whiteTexture );
    glBindTexture( GL_TEXTURE_2D, m_whiteTexture );
    constexpr std::array< unsigned char, 4 > white{ 255, 255, 255, 255 };
    glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA,
                  GL_UNSIGNED_BYTE, white.data() );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );

    glGenVertexArrays( 1, &m_screenVao );
    glGenBuffers( 1, &m_screenBuffer );
    glBindVertexArray( m_screenVao );
    glBindBuffer( GL_ARRAY_BUFFER, m_screenBuffer );
    bindAttributes();
    glBindVertexArray( 0 );

    const auto material = std::make_shared< const Material >( "basic_debug_box" );
    auto box = ModelCreator::create( "basic_debug_box", ModelShape::Box,
                                     glm::vec3{ 1.0F }, material );
    m_boxMesh = box.m_parts.front().mesh();
  }

  auto RendererBasic::release() noexcept -> void
  {
    if ( m_context <= 0 )
      return;

    if ( emscripten_webgl_make_context_current( m_context ) ==
         EMSCRIPTEN_RESULT_SUCCESS )
    {
      for ( const auto& entry : m_meshes )
      {
        const auto& mesh = entry.second;
        glDeleteVertexArrays( 1, &mesh.m_vao );
        glDeleteBuffers( 1, &mesh.m_vertices );
        glDeleteBuffers( 1, &mesh.m_indices );
      }

      for ( const auto& entry : m_textures )
        glDeleteTextures( 1, &entry.second );

      glDeleteTextures( 1, &m_whiteTexture );
      glDeleteVertexArrays( 1, &m_screenVao );
      glDeleteBuffers( 1, &m_screenBuffer );
      glDeleteProgram( m_program );
    }

    emscripten_webgl_destroy_context( m_context );
    m_context = 0;
  }

  auto RendererBasic::uniform( const char* name ) const -> GLint
  {
    return glGetUniformLocation( m_program, name );
  }

  auto RendererBasic::bindAttributes() -> void
  {
    const auto stride = static_cast< GLsizei >( sizeof( Vertex ) );

    glEnableVertexAttribArray( 0 );
    glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( Vertex, m_position ) ) );

    glEnableVertexAttribArray( 1 );
    glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( Vertex, m_normal ) ) );

    glEnableVertexAttribArray( 2 );
    glVertexAttribPointer( 2, 2, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( Vertex, m_uv ) ) );

    glEnableVertexAttribArray( 3 );
    glVertexAttribPointer( 3, 4, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( Vertex, m_color ) ) );
  }

  auto RendererBasic::meshBuffers( const Mesh& mesh ) -> const MeshBuffers&
  {
    auto [ entry, inserted ] = m_meshes.try_emplace( &mesh );
    auto& buffers = entry->second;

    if ( inserted )
    {
      glGenVertexArrays( 1, &buffers.m_vao );
      glGenBuffers( 1, &buffers.m_vertices );
      glGenBuffers( 1, &buffers.m_indices );

      glBindVertexArray( buffers.m_vao );
      glBindBuffer( GL_ARRAY_BUFFER, buffers.m_vertices );
      glBufferData( GL_ARRAY_BUFFER,
                    static_cast< GLsizeiptr >( mesh.m_vertices.size() * sizeof( Vertex ) ),
                    mesh.m_vertices.data(), GL_STATIC_DRAW );

      glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, buffers.m_indices );
      glBufferData( GL_ELEMENT_ARRAY_BUFFER,
                    static_cast< GLsizeiptr >( mesh.m_indices.size() * sizeof( GLuint ) ),
                    mesh.m_indices.data(), GL_STATIC_DRAW );

      bindAttributes();
      buffers.m_count = static_cast< GLsizei >( mesh.m_indices.size() );
    }

    return buffers;
  }

  auto RendererBasic::bindTexture( const Texture* texture, GLuint unit,
                                   bool repeat ) -> void
  {
    glActiveTexture( GL_TEXTURE0 + unit );

    if ( texture )
    {
      auto [ entry, inserted ] = m_textures.try_emplace( texture, 0U );

      if ( inserted )
      {
        glGenTextures( 1, &entry->second );
        glBindTexture( GL_TEXTURE_2D, entry->second );
        glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA,
                      static_cast< GLsizei >( texture->width() ),
                      static_cast< GLsizei >( texture->height() ), 0, GL_RGBA,
                      GL_UNSIGNED_BYTE, texture->pixels().data() );
        glGenerateMipmap( GL_TEXTURE_2D );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
      }
      else
        glBindTexture( GL_TEXTURE_2D, entry->second );
    }
    else
      glBindTexture( GL_TEXTURE_2D, m_whiteTexture );

    const GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap );
  }

  auto RendererBasic::transform( glm::vec3 position, glm::vec3 rotation ) -> glm::mat4
  {
    auto matrix = glm::translate( glm::mat4{ 1.0F }, position );
    matrix = glm::rotate( matrix, rotation.y, glm::vec3{ 0.0F, 1.0F, 0.0F } );
    matrix = glm::rotate( matrix, rotation.x, glm::vec3{ 1.0F, 0.0F, 0.0F } );

    return glm::rotate( matrix, rotation.z, glm::vec3{ 0.0F, 0.0F, 1.0F } );
  }

  auto RendererBasic::drawMesh( const Mesh& mesh, const glm::mat4& matrix,
                                const Material& material ) -> void
  {
    const auto mvp = m_viewProjection * matrix;

    glUniformMatrix4fv( uniform( "uMatrix" ), 1, GL_FALSE, glm::value_ptr( mvp ) );
    glUniformMatrix4fv( uniform( "uModel" ), 1, GL_FALSE, glm::value_ptr( matrix ) );

    glUniform4fv( uniform( "uColor" ), 1, glm::value_ptr( material.m_color ) );
    glUniform1f( uniform( "uCutoff" ),
                 material.m_alphaMode == AlphaMode::Mask ? material.m_alphaCutoff : 0.0F );

    // The demo uses at most two color layers. Normal mapping is deferred.
    const Material::Layer empty{};
    const auto& base = material.m_layers.empty() ? empty : material.m_layers.front();
    const auto& overlay = material.m_layers.size() > 1 ? material.m_layers[ 1 ] : empty;

    bindTexture( base.m_colorTexture.get(), 0, base.m_surfaceWrap == TextureWrap::Repeat );
    bindTexture( overlay.m_colorTexture.get(), 1, overlay.m_surfaceWrap == TextureWrap::Repeat );
    bindTexture( overlay.m_blendMaskTexture.get(), 2,
                 overlay.m_blendMaskWrap == TextureWrap::Repeat );

    glUniform2fv( uniform( "uBaseScale" ), 1, glm::value_ptr( base.m_surfaceUvScale ) );
    glUniform2fv( uniform( "uOverlayScale" ), 1, glm::value_ptr( overlay.m_surfaceUvScale ) );
    glUniform2fv( uniform( "uMaskScale" ), 1, glm::value_ptr( overlay.m_blendMaskUvScale ) );
    glUniform1f( uniform( "uBlend" ),
                 material.m_layers.size() > 1 ? overlay.m_blendWeight : 0.0F );

    if ( material.m_alphaMode == AlphaMode::Blend )
    {
      glEnable( GL_BLEND );
      glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
    }
    else
      glDisable( GL_BLEND );

    const auto& buffers = meshBuffers( mesh );
    glBindVertexArray( buffers.m_vao );
    glDrawElements( GL_TRIANGLES, buffers.m_count, GL_UNSIGNED_INT, nullptr );
  }

  auto RendererBasic::drawBoxes() -> void
  {
    Material material{ "basic_debug" };

    for ( const auto* box : m_boxes )
    {
      const auto dimensions = box->dimensions();

      if ( dimensions.x <= 0.0F || dimensions.y <= 0.0F ||
           dimensions.z <= 0.0F )
        continue;

      material.m_color = glm::vec4{ box->color(), 1.0F };
      drawMesh( m_boxMesh,
                glm::scale( transform( box->position(), box->rotation() ),
                            dimensions ), material );
    }
  }

  auto RendererBasic::beginTick() -> void
  {
    m_cameras.clear();
    m_boxes.clear();
    m_lights.clear();
    m_particles.clear();
    m_decals.clear();
    m_models.clear();
    m_sprites.clear();
    m_rectangles.clear();
    m_texts.clear();
    m_entities.clear();
  }

  auto RendererBasic::endTick() -> void
  {
  }

  auto RendererBasic::setPerformanceMetrics( const PerformanceMetrics& metrics ) -> void
  {
    m_metrics = metrics;
  }

  auto RendererBasic::pushCamera( const Camera* entity ) -> void
  {
    m_cameras.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushBox( const Box* entity ) -> void
  {
    m_boxes.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushLight( const Light* entity ) -> void
  {
    m_lights.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushParticles( const ParticleBatch* entity ) -> void
  {
    m_particles.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushDecal( const Decal* entity ) -> void
  {
    m_decals.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushModel( const ModelEntity* entity ) -> void
  {
    m_models.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushSprite( const Sprite* entity ) -> void
  {
    m_sprites.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushRectangle( const Rectangle* entity ) -> void
  {
    m_rectangles.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::pushText( const Text* entity ) -> void
  {
    m_texts.push_back( entity );
    m_entities.push_back( entity );
  }

  auto RendererBasic::drawMetrics( int width, int height ) -> void
  {
    // Fixed 3x5 glyphs for this diagnostic display only.
    constexpr std::array< std::string_view, 10 > digits{
        "111101101101111", "010110010010111", "111001111100111",
        "111001111001111", "101101111001001", "111100111001111",
        "111100111101111", "111001001001001", "111101111101111",
        "111101111001111" };

    const auto milliseconds = []( double value ) -> std::string
    {
      const auto hundredths = std::lround( value * 100.0 );
      const auto fraction = hundredths % 100;
      return std::to_string( hundredths / 100 ) + "." +
             ( fraction < 10 ? "0" : "" ) + std::to_string( fraction );
    };

    const auto label = "FPS " + std::to_string( std::lround( m_metrics.m_fps ) ) +
                       "\nTPS " + std::to_string( std::lround( m_metrics.m_tps ) ) +
                       "\nTICK " + milliseconds( m_metrics.m_tickMs ) + " MS" +
                       "\nRENDER " + milliseconds( m_metrics.m_renderMs ) + " MS";
    std::vector< Vertex > vertices;
    float x = 8.0F;
    float y = 8.0F;
    constexpr float pixel = 2.0F;

    for ( const char ch : label )
    {
      if ( ch == '\n' )
      {
        x = 8.0F;
        y += 7.0F * pixel;
        continue;
      }

      std::string_view glyph;

      if ( ch >= '0' && ch <= '9' )
        glyph = digits.at( static_cast< std::size_t >( ch - '0' ) );
      else if ( ch == 'F' )
        glyph = "111100110100100";
      else if ( ch == 'P' )
        glyph = "110101110100100";
      else if ( ch == 'S' )
        glyph = "111100111001111";
      else if ( ch == 'T' )
        glyph = "111010010010010";
      else if ( ch == 'I' )
        glyph = "111010010010111";
      else if ( ch == 'C' )
        glyph = "111100100100111";
      else if ( ch == 'K' )
        glyph = "101101110101101";
      else if ( ch == 'M' )
        glyph = "101111111101101";
      else if ( ch == 'R' )
        glyph = "110101110101101";
      else if ( ch == 'E' )
        glyph = "111100110100111";
      else if ( ch == 'N' )
        glyph = "101111111111101";
      else if ( ch == 'D' )
        glyph = "110101101101110";
      else if ( ch == '.' )
        glyph = "000000000000010";

      for ( std::size_t i = 0; i < glyph.size(); ++i )
      {
        if ( glyph[ i ] != '1' )
          continue;

        const float left = ( x + static_cast< float >( i % 3 ) * pixel ) *
                               2.0F / static_cast< float >( width ) - 1.0F;
        const auto row = i / 3;
        const float top = 1.0F - ( y + static_cast< float >( row ) * pixel ) *
                                    2.0F / static_cast< float >( height );
        const float right = left + pixel * 2.0F / static_cast< float >( width );
        const float bottom = top - pixel * 2.0F / static_cast< float >( height );

        const glm::vec3 a{ left, top, 0.0F };
        const glm::vec3 b{ right, top, 0.0F };
        const glm::vec3 c{ right, bottom, 0.0F };
        const glm::vec3 d{ left, bottom, 0.0F };

        for ( const auto& point : std::array{ a, b, c, a, c, d } )
          vertices.push_back( Vertex{ .m_position = point } );
      }

      x += 4.0F * pixel;
    }

    glDisable( GL_DEPTH_TEST );
    glDisable( GL_BLEND );

    glUniform1i( uniform( "uScreen" ), GL_TRUE );
    const glm::mat4 identity{ 1.0F };
    glUniformMatrix4fv( uniform( "uMatrix" ), 1, GL_FALSE, glm::value_ptr( identity ) );
    glUniformMatrix4fv( uniform( "uModel" ), 1, GL_FALSE, glm::value_ptr( identity ) );
    glUniform4f( uniform( "uColor" ), 1.0F, 1.0F, 1.0F, 1.0F );
    glUniform1f( uniform( "uCutoff" ), 0.0F );
    glUniform1f( uniform( "uBlend" ), 0.0F );

    bindTexture( nullptr, 0, false );
    bindTexture( nullptr, 1, false );
    bindTexture( nullptr, 2, false );

    glBindVertexArray( m_screenVao );
    glBindBuffer( GL_ARRAY_BUFFER, m_screenBuffer );
    glBufferData( GL_ARRAY_BUFFER,
                  static_cast< GLsizeiptr >( vertices.size() * sizeof( Vertex ) ),
                  vertices.data(), GL_STREAM_DRAW );
    glDrawArrays( GL_TRIANGLES, 0, static_cast< GLsizei >( vertices.size() ) );
  }

  auto RendererBasic::render( double ) -> void
  {
    // Render the last tick as submitted; deliberately ignore alpha.
    double cssWidth{};
    double cssHeight{};

    if ( emscripten_get_element_css_size( "#canvas", &cssWidth, &cssHeight ) !=
             EMSCRIPTEN_RESULT_SUCCESS ||
         !std::isfinite( cssWidth ) || !std::isfinite( cssHeight ) ||
         cssWidth < 1.0 || cssHeight < 1.0 )
      return;

    const auto width = static_cast< int >( cssWidth );
    const auto height = static_cast< int >( cssHeight );

    int oldWidth{};
    int oldHeight{};
    emscripten_get_canvas_element_size( "#canvas", &oldWidth, &oldHeight );

    if ( width != oldWidth || height != oldHeight )
      emscripten_set_canvas_element_size( "#canvas", width, height );

    glViewport( 0, 0, width, height );
    glEnable( GL_DEPTH_TEST );
    glDisable( GL_CULL_FACE );
    glClearColor( 0.08F, 0.1F, 0.12F, 1.0F );
    glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );

    glUseProgram( m_program );
    glUniform1i( uniform( "uBase" ), 0 );
    glUniform1i( uniform( "uOverlay" ), 1 );
    glUniform1i( uniform( "uMask" ), 2 );
    glUniform1i( uniform( "uScreen" ), GL_FALSE );

    // Basic renderer supports ambient lights and one point light only.
    // Spot, directional and light blocking are deferred.
    glm::vec3 ambientLight{ 0.0F };
    const Light* light{};

    for ( const auto* source : m_lights )
    {
      if ( source->type() == LightType::Ambient )
        ambientLight += source->color() * source->intensity();
      else if ( source->type() == LightType::Point )
        light = source;
    }

    const auto lightPosition = light ? light->position() : glm::vec3{ 0.0F };
    const auto lightColor = light ? light->color() * light->intensity() :
                                    glm::vec3{ 0.0F };

    glUniform3fv( uniform( "uAmbientLight" ), 1, glm::value_ptr( ambientLight ) );
    glUniform3fv( uniform( "uLightPosition" ), 1, glm::value_ptr( lightPosition ) );
    glUniform3fv( uniform( "uLightColor" ), 1, glm::value_ptr( lightColor ) );
    glUniform1f( uniform( "uLightRadius" ), light ? light->radius() : 0.0F );

    if ( !m_cameras.empty() )
    {
      const auto* camera = m_cameras.back();
      m_viewProjection = camera->projectionMatrix(
          static_cast< float >( width ) / static_cast< float >( height ) ) *
          camera->viewMatrix();

      for ( const auto* entity : m_models )
      {
        const auto matrix = transform( entity->position(), entity->rotation() );

        for ( const auto& part : entity->model().m_parts )
        {
          const auto* material = entity->materialOverride() ?
              entity->materialOverride() : part.material().get();

          drawMesh( part.mesh(), matrix, *material );
        }
      }

      drawBoxes();
    }

    drawMetrics( width, height );
    glBindVertexArray( 0 );
  }
}  // namespace engine
