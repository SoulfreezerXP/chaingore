#include "renderer/renderer_rich.h"

#include <GLES3/gl3.h>
#include <emscripten/em_types.h>
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <emscripten/html5_webgl.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/matrix.hpp>
#include <limits>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "engine/game/asset_id.h"
#include "engine/game/asset_reader_interface.h"
#include "engine/game/bone.h"
#include "engine/game/camera.h"
#include "engine/game/decal.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/filled_area.h"
#include "engine/game/light.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/particle_batch.h"
#include "engine/game/rectangle.h"
#include "engine/game/render_state.h"
#include "engine/game/sprite.h"
#include "engine/game/text.h"
#include "engine/game/texture.h"
#include "engine/renderer/collision_debug.h"
#include "engine/renderer/performance_metrics.h"

extern "C" auto webUploadTextLine( const char* utf8, int height, int maxSize ) -> int;

namespace renderer
{
  using engine::game::AssetId;
  using engine::game::AssetType;
  using engine::game::LightType;

  namespace
  {
    constexpr GLsizei shadowSize = 1024;
    constexpr GLsizei overviewSize = 512;
    constexpr float hazeDistance = engine::game::Camera::visibilityDistance;
    // Display-authored tints need conversion. Texture sampling itself already
    // returns linear colour. Alpha, normals, light energy and AO are linear.
    constexpr auto colorSpace = R"glsl(
vec3 linearColor(vec3 c)
{
  return mix(pow((c + 0.055) / 1.055, vec3(2.4)), c / 12.92, lessThanEqual(c, vec3(0.04045)));
}
vec3 encodeColor(vec3 c)
{
  return mix(1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, 12.92 * c, lessThanEqual(c, vec3(0.0031308)));
}
// One stop of headroom even on fixed-point targets. Keep alpha unscaled.
const float exposureScale = 0.5;
)glsl";

    // Both the sky and the farthest visible geometry converge on this mist.
    constexpr auto atmosphere = R"glsl(
uniform vec3 uAmbientLight;
uniform vec3 uKeyDirection;
uniform vec3 uKeyRadiance;
vec3 horizon(vec3 ray)
{
  float facing = max(dot(ray, uKeyDirection), 0.0);
  float glow = facing * facing;
  vec3 air = uAmbientLight * vec3(0.38, 0.46, 0.55) + uKeyRadiance * 0.012;
  return air + uKeyRadiance * vec3(0.38, 0.22, 0.13) * glow * glow * glow;
}
float hash(vec2 p)
{
  vec3 v = fract(p.xyx * vec3(0.1031, 0.1030, 0.0973));
  v += dot(v, v.yzx + 33.33);
  return fract((v.x + v.y) * v.z);
}
float noise(vec2 p)
{
  vec2 i = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash(i), hash(i + vec2(1,0)), f.x),
             mix(hash(i + vec2(0,1)), hash(i + vec2(1,1)), f.x), f.y);
}
vec3 skyColor(vec3 ray)
{
  float height = max(ray.y, 0.0);
  vec3 color = mix(horizon(ray), uAmbientLight * vec3(0.04, 0.06, 0.115),
                   1.0 - exp(-3.7 * height));
  if (height > 0.0 && uKeyDirection.y > 0.0)
  {
    float d = length(ray - uKeyDirection);
    // Break up the cloud banks with the same three noise samples. Only
    // their thin edges catch the sun. Fade into the scene mist at the horizon.
    vec2 p = ray.xz * (3.4 / (height + 0.08));
    float bank = noise(p);
    float curl = noise(p * 2.65 + bank);
    float cloud = 0.56 * bank + 0.29 * curl + 0.15 * noise(p * 7.3 + curl);
    float sky = smoothstep(0.02, 0.19, height);
    float veil = smoothstep(0.37, 0.68, cloud);
    float light = exp(-3.8 * d);
    vec3 glow = uKeyRadiance * vec3(0.84, 0.54, 0.29);
    color += sky * glow * (0.58 * light + 0.39 * exp(-32.0 * d));
    vec3 shade = uAmbientLight * vec3(0.1, 0.11, 0.17) + glow * light * 0.2;
    color = mix(color, shade, 0.81 * sky * veil);
    color += glow * (1.55 * light * sky * veil * (1.0 - veil));
    color = mix(color, uKeyRadiance * vec3(3.8, 3.2, 2.1),
                (1.0 - smoothstep(0.015, 0.017, d)) * (1.0 - 0.32 * veil));
  }
  return color;
}
)glsl";
    // Two mat4s per model leave eight of WebGL2's 256 guaranteed vertex
    // uniform vectors for the other uniforms. Effects use five vec4s each.
    constexpr std::size_t modelInstanceCapacity = 31;
    constexpr std::size_t effectInstanceCapacity = 32;
    constexpr GLuint texturesPerLayer = 3;
    constexpr std::size_t materialHeaderSize = 2;
    constexpr std::size_t vectorsPerLayer = 2;
    constexpr GLenum maxAnisotropy = 0x84FF;
    constexpr GLenum textureAnisotropy = 0x84FE;

    auto lightUniform( std::size_t index, const char* field ) -> std::string
    {
      return "uLights[" + std::to_string( index ) + "]." + field;
    }

    auto directionalShadowMatrix( const glm::mat4& projection,
                                  const glm::mat4& view, glm::vec3 eye,
                                  glm::vec3 direction, glm::vec3 up,
                                  glm::vec3 lower, glm::vec3 upper )
        -> glm::mat4
    {
      const auto sceneCenter = ( lower + upper ) * 0.5F;
      const auto half = ( upper - lower ) * 0.5F;
      auto center = sceneCenter;
      auto radius = glm::length( half );

      // Bound the visible part of an orthographic view by the scene's height.
      // Perspective views use a stable local shadow footprint below.
      const auto axes = glm::transpose( glm::mat3{ view } );
      const auto forward = -axes[ 2 ];
      if ( projection[ 3 ][ 3 ] == 1.0F && std::abs( forward.y ) > 0.0F )
      {
        const auto halfWidth = 1.0F / projection[ 0 ][ 0 ];
        const auto halfHeight = 1.0F / projection[ 1 ][ 1 ];
        const auto halfDepth = ( half.y + std::abs( axes[ 0 ].y ) * halfWidth +
                                 std::abs( axes[ 1 ].y ) * halfHeight ) /
                               std::abs( forward.y );
        const auto viewRadius =
            glm::length( glm::vec3{ halfWidth, halfHeight, halfDepth } );
        if ( viewRadius < radius )
        {
          center = eye + forward * ( ( sceneCenter.y - eye.y ) / forward.y );
          radius = viewRadius;
        }
      }

      // Keep a world-anchored texel grid as submissions enter and leave.
      // Leave space for rounding the centre and the shadow filter footprint.
      constexpr float usable = 1.0F - 4.0F / shadowSize;
      radius = std::exp2(
          std::ceil( std::log2( std::max( radius / usable, 1.0F ) ) ) );
      if ( projection[ 3 ][ 3 ] == 0.0F )
      {
        radius = 32.0F;
        center = eye + forward * ( radius * 0.5F );
      }
      const auto texel = 2.0F * radius / shadowSize;
      const auto lightView = glm::lookAtRH( glm::vec3{ 0.0F }, direction, up );
      const auto origin =
          glm::round( glm::mat3{ lightView } * center / texel ) * texel;

      // Off-camera casters still need the entire depth along the light ray.
      const auto distance =
          std::abs( glm::dot( direction, sceneCenter - center ) ) +
          glm::dot( glm::abs( direction ), half );
      const auto depth = std::ceil( ( distance + texel ) / radius ) * radius;
      const auto ortho =
          glm::orthoRH_NO( -radius, radius, -radius, radius, -depth, depth );
      return glm::translate( ortho, -origin ) * lightView;
    }
    auto attachmentPose( std::span< const engine::game::TransformStep > path,
                         float alpha ) -> engine::game::TransformState
    {
      const auto& root = path.front();
      const auto position =
          glm::mix( root.m_from.m_position, root.m_to.m_position, alpha );
      return engine::game::samplePath( path, alpha, position );
    }
  }  // namespace

  RendererRich::RendererRich()
  {
    try
    {
      // Retain capacity across ticks; grow only when the scene exceeds it.
      constexpr std::size_t initialPoseCapacity{ 1024 };
      m_previousPoses.reserve( initialPoseCapacity );
      m_currentPoses.reserve( initialPoseCapacity );
      initialize();
    }
    catch ( ... )
    {
      release();

      throw;
    }
  }

  RendererRich::~RendererRich()
  {
    release();
  }

  auto RendererRich::compileShader( GLenum type, const char* source ) -> GLuint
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

  auto RendererRich::initialize() -> void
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

    glGetIntegerv( GL_SAMPLES, &m_samples );
    if ( m_samples <= 1 )
      m_samples = 0;
    // Prefer a packed HDR target at the canvas sample count. Use a fixed
    // point target on devices without multisampled float colour.
    const auto supported = [ this ]( GLenum format ) -> bool
    {
      if ( !m_samples )
        return true;
      std::array< GLint, 16 > counts{};
      glGetInternalformativ( GL_RENDERBUFFER, format, GL_SAMPLES,
                             static_cast< GLsizei >( counts.size() ),
                             counts.data() );
      return std::ranges::contains( counts, m_samples );
    };
    if ( emscripten_webgl_enable_extension( m_context,
                                            "EXT_color_buffer_float" ) &&
         supported( GL_R11F_G11F_B10F ) )
      m_worldFormat = GL_R11F_G11F_B10F;
    else
      m_worldFormat = supported( GL_SRGB8_ALPHA8 ) ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    glGetIntegerv( GL_MAX_TEXTURE_SIZE, &m_maxTextureSize );
    // A uniform block fits larger rigs than the minimum WebGL2 vertex uniforms.
    GLint blockBytes{};
    glGetIntegerv( GL_MAX_UNIFORM_BLOCK_SIZE, &blockBytes );
    m_boneCapacity = static_cast< std::size_t >( blockBytes ) / sizeof( glm::mat4 );
    glGenBuffers( 1, &m_boneBuffer );
    glBindBufferBase( GL_UNIFORM_BUFFER, 0, m_boneBuffer );
    glBufferData( GL_UNIFORM_BUFFER, blockBytes, nullptr, GL_DYNAMIC_DRAW );

    glGenTextures( 1, &m_whiteTexture );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_whiteTexture );
    constexpr std::array< unsigned char, 4 > white{ 255, 255, 255, 255 };
    glTexImage3D( GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, 1, 1, 1, 0, GL_RGBA,
                  GL_UNSIGNED_BYTE, white.data() );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR );

    // Separate sampler state is necessary when a shared texture is used with
    // different wrap modes in the same material.
    glGenSamplers( 1, &m_repeatSampler );
    glGenSamplers( 1, &m_clampSampler );
    const bool anisotropic =
        emscripten_webgl_enable_extension( m_context, "EXT_texture_filter_anisotropic" );
    GLfloat anisotropy = 1.0F;

    if ( anisotropic )
      glGetFloatv( maxAnisotropy, &anisotropy );

    for ( const auto sampler : { m_repeatSampler, m_clampSampler } )
    {
      const auto wrap = sampler == m_repeatSampler ? GL_REPEAT : GL_CLAMP_TO_EDGE;
      glSamplerParameteri( sampler, GL_TEXTURE_WRAP_S, wrap );
      glSamplerParameteri( sampler, GL_TEXTURE_WRAP_T, wrap );
      glSamplerParameteri( sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
      glSamplerParameteri( sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR );

      if ( anisotropic )
        glSamplerParameterf( sampler, textureAnisotropy, anisotropy );
    }

    // A complete, unrelated array remains bound during the depth pass.
    // WebGL must never sample the depth attachment being rendered.
    glGenTextures( 1, &m_dummyShadowTexture );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_dummyShadowTexture );
    glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_DEPTH_COMPONENT24, 1, 1, 1 );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
    glBindTexture( GL_TEXTURE_2D_ARRAY, 0 );
    glGenVertexArrays( 1, &m_screenVao );
    glGenBuffers( 1, &m_screenBuffer );
    m_metricsVertexCount = 0;
    glBindVertexArray( m_screenVao );
    glBindBuffer( GL_ARRAY_BUFFER, m_screenBuffer );
    bindAttributes();
    glBindVertexArray( 0 );

    // The full-screen triangle carries world-space rays, independent of translation.
    constexpr auto skyVertex = R"glsl(#version 300 es
uniform mat3 uRays;
out vec3 direction;
void main()
{
  vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
  direction = uRays * vec3(p, -1.0);
  gl_Position = vec4(p, 1.0, 1.0);
}
)glsl";
    const auto skyFragment =
        std::string{ "#version 300 es\nprecision highp float;\n" } +
        colorSpace + atmosphere + R"glsl(
in vec3 direction;
out vec4 result;
void main()
{
  vec3 color = skyColor(normalize(direction));
  result = vec4(color * exposureScale, 1.0);
}
)glsl";
    m_skyProgram = linkProgram( skyVertex, skyFragment.c_str() );
    m_skyRays = glGetUniformLocation( m_skyProgram, "uRays" );
    m_skyAmbient = glGetUniformLocation( m_skyProgram, "uAmbientLight" );
    m_skyDirection = glGetUniformLocation( m_skyProgram, "uKeyDirection" );
    m_skyRadiance = glGetUniformLocation( m_skyProgram, "uKeyRadiance" );

    constexpr auto displayVertex = R"glsl(#version 300 es
void main()
{
  vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
  gl_Position = vec4(p, 0.0, 1.0);
}
)glsl";
    const auto displayFragment =
        std::string{ "#version 300 es\nprecision highp float;\n" } +
        colorSpace + R"glsl(
uniform highp sampler2D uWorld;
out vec4 result;
void main()
{
  vec3 c = texelFetch(uWorld, ivec2(gl_FragCoord.xy), 0).rgb / exposureScale;
  // Cool the shadows gently and let warm local lights keep their colour.
  float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
  float shade = 1.0 - smoothstep(0.018, 0.18, y);
  c = mix(vec3(y), c, 0.97 - 0.10 * shade);
  c *= mix(vec3(1.035, 1.0, 0.965), vec3(0.86, 0.96, 1.11), shade);
  c += vec3(0.0011, 0.00165, 0.0026) * shade;
  // A continuous shoulder compresses peaks without shifting their hue.
  float peak = max(max(c.r, c.g), c.b);
  float excess = max(0.0, peak - 0.44);
  c *= min(peak, 0.44 + 0.56 * excess / (0.56 + excess)) / max(peak, 1e-6);
  result = vec4(encodeColor(c), 1.0);
}
)glsl";
    m_displayProgram = linkProgram( displayVertex, displayFragment.c_str() );

    // A screen pass also works before the first camera or scene shader.
    static constexpr auto quadVertex = R"glsl(#version 300 es
uniform vec4 uRect;
uniform vec4 uRotation;
out vec2 uv;
void main()
{
  uv = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  vec2 p = uRect.xy + 0.5 * uRect.zw + mat2(uRotation.xy, uRotation.zw) * ((uv - 0.5) * uRect.zw);
  gl_Position = vec4(p * vec2(2.0, -2.0) + vec2(-1.0, 1.0), 0.0, 1.0);
}
)glsl";
    constexpr auto quadFragment = R"glsl(#version 300 es
precision highp float;
uniform highp sampler2DArray uTexture;
uniform float uSlice;
uniform vec4 uColor;
in vec2 uv;
out vec4 result;
void main()
{
  result = uColor * texture(uTexture, vec3(uv, uSlice));
}
)glsl";
    const auto makeQuad = []( const char* fragment ) -> QuadProgram
    {
      const auto program = linkProgram( quadVertex, fragment );
      return { .m_program = program,
               .m_rect = glGetUniformLocation( program, "uRect" ),
               .m_rotation = glGetUniformLocation( program, "uRotation" ),
               .m_color = glGetUniformLocation( program, "uColor" ),
               .m_slice = glGetUniformLocation( program, "uSlice" ) };
    };
    m_quad = makeQuad( quadFragment );
    // Keep the normal quad shader and its texture fetch independent of fills.
    const std::string fillFragment =
        "#version 300 es\n#define SAMPLES " +
        std::to_string( engine::game::FilledArea::Surface{}.size() ) + R"glsl(
precision highp float;
uniform highp sampler2DArray uTexture;
uniform highp sampler2DArray uMask;
uniform float uSlice;
uniform float uMaskSlice;
uniform vec4 uColor;
uniform float uSurface[SAMPLES];
in vec2 uv;
out vec4 result;
void main()
{
  float x = clamp(uv.x, 0.0, 1.0) * float(SAMPLES - 1);
  int i = min(int(x), SAMPLES - 2);
  float h = mix(uSurface[i], uSurface[i+1], x - float(i));
  float d = uv.y + h - 1.0;
  float coverage = clamp(0.5 + d / max(fwidth(d), 0.000001), 0.0, 1.0);
  result = uColor * texture(uTexture, vec3(uv, uSlice));
  result.a *= texture(uMask, vec3(uv, uMaskSlice)).a *
              (h <= 0.0 ? 0.0 : h >= 1.0 ? 1.0 : coverage);
}
)glsl";
    m_fill = makeQuad( fillFragment.c_str() );
    m_surface = glGetUniformLocation( m_fill.m_program, "uSurface[0]" );
    m_maskSlice = glGetUniformLocation( m_fill.m_program, "uMaskSlice" );
    glUseProgram( m_fill.m_program );
    glUniform1i( glGetUniformLocation( m_fill.m_program, "uMask" ), 1 );

    prepareEffects();

    // Debug boxes are generated and owned entirely by this renderer.
    m_boxBuffers =
        uploadMesh( engine::game::Mesh::createBox( glm::vec3{ 1.0F } ) );
    glBindVertexArray( 0 );
  }


  auto RendererRich::prepareProgram( std::size_t layers, std::size_t lights,
                                      std::size_t shadowMaps ) -> void
  {
    layers = std::max( layers, std::size_t{ 1 } );

    // Reuse the compiled shader while the active lights fit its uniform arrays.
    if ( m_program && m_layerSlots >= layers &&
         m_lightUniforms.size() >= lights && m_shadowSlots >= shadowMaps )
      return;

    GLint units{};
    GLint vectors{};
    glGetIntegerv( GL_MAX_TEXTURE_IMAGE_UNITS, &units );
    glGetIntegerv( GL_MAX_FRAGMENT_UNIFORM_VECTORS, &vectors );

    // Reserve one unit for all shadow maps, and never silently omit layers.
    if ( units < 1 || layers > static_cast< std::size_t >( units - 1 ) / texturesPerLayer )
      throw std::runtime_error( "Rich renderer: material exceeds texture unit limit" );

    // Reserve room for nearby lights entering the frustum during a turn.
    // Fall back to the exact request if spare slots would exceed the GPU budget.
    const auto layerCapacity = std::max( layers, m_layerSlots );
    const auto lightCapacity = std::bit_ceil(
        std::max( { lights, m_lightUniforms.size(), std::size_t{ 16 } } ) );
    const auto shadowCapacity = std::bit_ceil( std::max( { shadowMaps, m_shadowSlots, std::size_t{ 4 } } ) );
    if ( std::cmp_less_equal( 32 + layerCapacity * vectorsPerLayer +
                                  lightCapacity * 7 + shadowCapacity * 4,
                              vectors ) )
    {
      layers = layerCapacity;
      lights = lightCapacity;
      shadowMaps = shadowCapacity;
    }

    // Include both vectors per layer plus the shared material and camera state.
    if ( vectors < 32 ||
         32 + layers * vectorsPerLayer + lights * 7 + shadowMaps * 4 >
             static_cast< std::size_t >( vectors ) )
      throw std::runtime_error( "Rich renderer: lights/layers exceed fragment uniform limit" );

    std::string vertex = "#version 300 es\n";
    vertex += "#define BONE_CAPACITY " + std::to_string( m_boneCapacity ) + "\n";
    vertex += "#define INSTANCE_CAPACITY " +
              std::to_string( modelInstanceCapacity ) + "\n";
    vertex += R"glsl(
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 surfaceUv;
layout(location=3) in vec4 color;
layout(location=4) in vec2 maskUv;
layout(location=5) in uvec4 joints;
layout(location=6) in vec4 weights;
layout(std140) uniform Skeleton { mat4 bones[BONE_CAPACITY]; };
// Zero selects rigid geometry. Positive values are one-based offsets
// into the current skeleton block, including its first matrix.
uniform int uSkin;
uniform int uPartBone;
uniform mat4 uMatrix[INSTANCE_CAPACITY];
uniform bool uDepthPass;
uniform mat4 uModel[INSTANCE_CAPACITY];
out vec3 worldPosition;
out vec3 worldNormal;
out vec2 surfaceTexcoord;
out vec2 maskTexcoord;
out vec4 vertexColor;
void main()
{
  vec4 p = vec4(position, 1.0);
  mat4 model = uModel[gl_InstanceID];
  mat3 basis = mat3(model);
  if (uSkin > 0)
  {
    int first = uSkin - 1;
    mat4 skin = mat4(0.0);
    for (int i = 0; i < 4; ++i)
      if (weights[i] > 0.0)
        skin += weights[i] * bones[first + int(joints[i])];
    if (skin[3][3] == 0.0)
      skin = uPartBone >= 0 ? bones[first + uPartBone] : mat4(1.0);
    p = skin * p;
    basis *= mat3(skin);
  }
  gl_Position = uMatrix[gl_InstanceID] * p;
  surfaceTexcoord = surfaceUv;
  maskTexcoord = maskUv;
  vertexColor = color;
  if (uDepthPass)
  {
    worldPosition = vec3(0.0);
    worldNormal = vec3(0.0, 1.0, 0.0);
    return;
  }
  worldPosition = (model * p).xyz;
  worldNormal = transpose(inverse(basis)) * normal;
}
)glsl";

    std::string fragment = "#version 300 es\n";
    const auto materialSize = materialHeaderSize + vectorsPerLayer * layers;
    fragment +=
        "#define MATERIAL_SIZE " + std::to_string( materialSize ) + "\n";
    fragment += "#define LIGHT_SLOTS " + std::to_string( std::max( lights, std::size_t{ 1 } ) ) + "\n";
    fragment += "#define SHADOW_SLOTS " + std::to_string( std::max( shadowMaps, std::size_t{ 1 } ) ) + "\n";
    fragment += R"glsl(
precision highp float;
precision highp int;
precision highp sampler2DArray;
in vec3 worldPosition;
in vec3 worldNormal;
in vec2 surfaceTexcoord;
in vec2 maskTexcoord;
in vec4 vertexColor;
// Color, then (alpha cutoff, specular strength, roughness, layer count).
// Each layer adds (color, normal, mask slices, blend weight) and normal scale.
uniform vec4 uMaterial[MATERIAL_SIZE];
uniform float uOpacity;
uniform vec3 uCameraPosition;
uniform vec3 uViewDirection;
uniform bool uPerspective;
uniform float uHazeDistance;
uniform bool uScreen;
uniform bool uMap;
uniform int uSkin;
uniform bool uDepthPass;
uniform bool uAlphaToCoverage;
uniform int uLightCount;
struct LightData
{
  int type;
  vec3 position;
  vec3 direction;
  vec3 color;
  float radius;
  float cone;
  int shadow;
};
uniform LightData uLights[LIGHT_SLOTS];
uniform sampler2DArray uShadowMaps;
uniform int uContactLayer;
uniform vec4 uContactScale;
uniform mat4 uWorldFromClip;
uniform mat4 uShadowMatrix[SHADOW_SLOTS];
out vec4 result;

vec3 safeNormal(vec3 v, vec3 fallback)
{
  float l = dot(v, v);
  return l > 1e-12 ? v * inversesqrt(l) : fallback;
}

// Construct a tangent frame from position/UV derivatives. No change to
// Vertex or the asset format is needed; mirrored UVs retain handedness.
mat3 normalFrame(vec3 n, vec2 uv)
{
  vec3 dx = dFdx(worldPosition);
  vec3 dy = dFdy(worldPosition);
  vec2 du = dFdx(uv);
  vec2 dv = dFdy(uv);
  float det = du.x * dv.y - du.y * dv.x;
  if (abs(det) < 1e-12) return mat3(0.0);
  vec3 t = (dx * dv.y - dy * du.y) / det;
  vec3 b = (dy * du.x - dx * dv.x) / det;
  t -= n * dot(t, n);
  if (dot(t, t) < 1e-12) return mat3(0.0);
  t = normalize(t);
  b = cross(n, t) * (dot(cross(n, t), b) < 0.0 ? -1.0 : 1.0);
  return mat3(t, b, n);
}
vec3 mappedNormal(vec3 n, mat3 frame, vec3 sampleNormal, float strength)
{
  vec3 v = sampleNormal * 2.0 - 1.0;
  v.xy *= strength;
  return safeNormal(frame * v, n);
}

int pointFace(vec3 d)
{
  vec3 a = abs(d);
  if (a.x >= a.y && a.x >= a.z) return d.x >= 0.0 ? 0 : 1;
  if (a.y >= a.z) return d.y >= 0.0 ? 2 : 3;
  return d.z >= 0.0 ? 4 : 5;
}

float visibility(int index, vec3 n, vec3 l, bool directional)
{
  if (index < 0) return 1.0;
  vec4 clip = uShadowMatrix[index] * vec4(worldPosition, 1.0);
  if (clip.w <= 0.0) return 1.0;
  vec3 p = clip.xyz / clip.w * 0.5 + 0.5;
  if (any(lessThan(p, vec3(0.0))) || any(greaterThan(p, vec3(1.0)))) return 1.0;
  float bias = max(0.00002, 0.0001 * (1.0 - max(dot(n, l), 0.0)));
  ivec2 size = textureSize(uShadowMaps, 0).xy;
  vec2 pixel = p.xy * vec2(size);
  ivec2 center = ivec2(floor(pixel));
  vec2 f = fract(pixel);
  // Slide a two-texel box continuously across the nine depth comparisons.
  // Equal weights would replace a whole row at each texel boundary.
  vec3 wx = vec3(1.0 - f.x, 1.0, f.x) * 0.5;
  vec3 wy = vec3(1.0 - f.y, 1.0, f.y) * 0.5;
  vec2 slope = vec2(0.0);
  if (directional)
  {
    // Orthographic shadow axes are perpendicular. Project the receiver plane
    // into depth per texel so a sloping surface does not shadow itself.
    mat3 axes = transpose(mat3(uShadowMatrix[index]));
    float facing = dot(n, l);
    if (facing > 0.1)
      slope = vec2(dot(n, axes[0]), dot(n, axes[1])) * length(axes[2])
              / (facing * vec2(dot(axes[0], axes[0]), dot(axes[1], axes[1])) * vec2(size));
  }
  float shadow = 0.0;
  for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x)
    {
      ivec2 tap = clamp(center + ivec2(x, y), ivec2(0), size - 1);
      float depth = texelFetch(uShadowMaps, ivec3(tap, index), 0).r;
      float receiver = p.z + min(dot(slope, vec2(tap) + 0.5 - pixel), 0.0);
      shadow += wx[x + 1] * wy[y + 1] * step(receiver - bias, depth);
    }
  if (directional && uPerspective)
  {
    vec2 edge = abs(p.xy * 2.0 - 1.0);
    shadow = mix(shadow, 1.0, smoothstep(0.75, 0.99, max(edge.x, edge.y)));
  }
  return shadow;
}

// Short-range screen-space occlusion. Reconstruct actual texel centres, not the
// requested UVs, so a sloping plane does not shade itself. No temporal jitter.
float contactOcclusion(vec3 normal)
{
  vec2 uv = gl_FragCoord.xy * uContactScale.xy;
  const float radius = 0.62;
  vec2 size = vec2(textureSize(uShadowMaps, 0).xy);
  vec2 footprint = uContactScale.zw * (radius * gl_FragCoord.w);
  vec2 dir = vec2(1.0, 0.0);
  float occlusion = 0.0;
  for (int i = 0; i < 9; ++i)
  {
    dir = mat2(-0.73737, 0.67549, -0.67549, -0.73737) * dir;
    vec2 pixel = floor((uv + dir * footprint * (0.066 + float(i) * 0.079)) * size);
    if (any(lessThan(pixel, vec2(0.0))) || any(greaterThanEqual(pixel, size))) continue;
    float z = texelFetch(uShadowMaps, ivec3(ivec2(pixel), uContactLayer), 0).r;
    if (z >= 1.0) continue;
    vec4 clip = vec4(vec3((pixel + 0.5) / size, z) * 2.0 - 1.0, 1.0);
    vec4 samplePoint = uWorldFromClip * clip;
    vec3 delta = samplePoint.xyz / samplePoint.w - worldPosition;
    float d2 = max(dot(delta, delta), 1e-6);
    float facing = max(0.0, (dot(normal, delta) - 0.012) * inversesqrt(d2) - 0.045);
    occlusion += facing * max(0.0, 1.0 - d2 / (radius * radius));
  }
  return min(occlusion * (2.65 / 9.0), 0.72);
}

void applyLight(LightData light, vec3 n, vec3 geometric, vec3 v, float exponent, float gain, float rim,
                inout vec3 diffuse, inout vec3 specular)
{
  vec3 l = -light.direction;
  float attenuation = 1.0;
  int shadowIndex = light.shadow;
  // 1 = Point, 2 = Spot, 3 = Directional; ambient is accumulated on CPU.
  if (light.type != 3)
  {
    vec3 delta = light.position - worldPosition;
    float distanceToLight = length(delta);
    if (light.radius <= 0.0 || distanceToLight >= light.radius || distanceToLight < 1e-5) return;
    l = delta / distanceToLight;
    attenuation = 1.0 - distanceToLight / light.radius;
    if (light.type == 2 && dot(-l, light.direction) < light.cone) return;
    if (light.type == 1 && shadowIndex >= 0) shadowIndex += pointFace(-delta);
  }
  float lambert = max(dot(n, l), 0.0);
  if (lambert <= 0.0) return;
  vec3 radiance = light.color * attenuation * visibility(shadowIndex, geometric, l, light.type == 3);
  diffuse += radiance * lambert;
  if (uMaterial[1].y <= 0.0) return;
  vec3 halfVector = safeNormal(l + v, n);
  float highlight = pow(max(dot(n, halfVector), 0.0), exponent);
  specular += radiance * lambert * highlight * gain;
  // Grazing light on articulated surfaces uses the existing light and shadow.
  if (rim > 0.0)
    specular += radiance * rim * max(dot(geometric, l), 0.0) * (1.0 - dot(l, v));
}
)glsl";

    fragment += colorSpace;
    fragment += atmosphere;

    // WebGL2 requires constant sampler indices. The sampler values select
    // resident texture units independently of each layer's position.
    fragment += "uniform sampler2DArray uMaps[" +
                std::to_string( layers * texturesPerLayer ) + "];\n";

    fragment += R"glsl(
void main()
{
  // All surfaces sharing an opacity use the same coverage at a given pixel.
  // Keep the pattern fixed between frames and preserve regular depth writes.
  if (!uScreen && uOpacity < 1.0)
  {
    vec2 pixel = floor(gl_FragCoord.xy);
    float threshold = fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
    if (threshold >= uOpacity) discard;
  }
  vec4 surface = vec4(1.0);
  vec3 geometric = safeNormal(worldNormal, vec3(0.0, 1.0, 0.0));
  vec3 n = geometric;
  // Every layer uses the same surface UVs and geometric normal.
  bool lit = !uDepthPass && !uScreen && !uMap;
  bool painted = false;
  float roughnessScale = 1.0;
  mat3 frame = mat3(0.0);
  bool hasFrame = false;
)glsl";

    for ( std::size_t i = 0; i < layers; ++i )
    {
      const auto k = std::to_string( i );
      const auto slot = i * texturesPerLayer;
      const auto offset = materialHeaderSize + vectorsPerLayer * i;
      fragment += "  if (int(uMaterial[1].w) > " + k + ") {\n";
      fragment +=
          "    vec4 layer = uMaterial[" + std::to_string( offset ) + "];\n";
      fragment += "    float mask = layer.z < 0.0 ? 1.0 : texture(uMaps[" +
                  std::to_string( slot + 2 ) +
                  "], vec3(maskTexcoord, layer.z)).r;\n";
      fragment += "    float w = clamp(mask * layer.w, 0.0, 1.0);\n";
      fragment += "    painted = painted || layer.x >= 0.0;\n";
      fragment +=
          "    vec4 paint = layer.x < 0.0 ? vec4(1.0) : texture(uMaps[" +
          std::to_string( slot ) + "], vec3(surfaceTexcoord, layer.x));\n";
      fragment +=
          "    surface = mix(surface, paint, w);\n";
      fragment += R"glsl(    if (lit) {
      if (!hasFrame && layer.y >= 0.0)
      {
        frame = normalFrame(geometric, surfaceTexcoord);
        hasFrame = true;
      }
)glsl";
      fragment
          .append(
              "      vec4 detail = layer.y < 0.0 ? vec4(0.5, 0.5, 1.0, 1.0) : "
              "texture(uMaps[" )
          .append( std::to_string( slot + 1 ) )
          .append(
              "], vec3(surfaceTexcoord, layer.y));\n"
              "      roughnessScale = mix(roughnessScale, detail.a, w);\n"
              "      vec3 layerNormal = layer.y < 0.0 ? geometric : "
              "mappedNormal(geometric, frame, detail.rgb, uMaterial[" )
          .append( std::to_string( offset + 1 ) )
          .append( "].x);\n" );
      fragment += "      n = safeNormal(mix(n, layerNormal, w), geometric);\n";
      fragment += "    }\n  }\n";
    }

    fragment += R"glsl(
  // Without a colour atlas, vertex paint is the authored colour. On textured
  // meshes it is a linear multiplier, including baked creases.
  vec4 tint = uMaterial[0];
  if (lit || uMap)
  {
    tint.rgb = linearColor(max(tint.rgb, vec3(0.0)));
    tint.rgb *= painted ? vertexColor.rgb : linearColor(max(vertexColor.rgb, vec3(0.0)));
  }
  else tint.rgb *= vertexColor.rgb;
  surface *= vec4(tint.rgb, tint.a * vertexColor.a);
  float cutoff = uMaterial[1].x;
  if (uAlphaToCoverage)
  {
    // Keep the mask threshold at half coverage. Fully transparent and
    // fully opaque texels keep their endpoints, even for asymmetric cutoffs.
    float width = min(cutoff, 1.0 - cutoff);
    surface.a = width > 0.0 ? clamp(0.5 + (surface.a - cutoff) * (0.5 / width), 0.0, 1.0)
                            : step(cutoff, surface.a);
  }
  else if (surface.a < cutoff) discard;
  if (uScreen || uDepthPass) { result = surface; return; }
  if (uMap)
  {
    result = vec4(encodeColor(max(surface.rgb, vec3(0.0))) * uAmbientLight, surface.a);
    return;
  }
  float occlusion = uContactLayer >= 0 ? contactOcclusion(geometric) : 0.0;
  // Cool open sky above, weaker reflected light from the ground below.
  vec3 hemisphere = mix(vec3(0.58, 0.43, 0.32), vec3(0.91, 1.04, 1.23),
                        0.5 + 0.5 * n.y);
  vec3 diffuse = uAmbientLight * hemisphere * (1.0 - occlusion);
  vec3 specular = vec3(0.0);
  vec3 v = uPerspective ? safeNormal(uCameraPosition - worldPosition, uViewDirection) : uViewDirection;
  float exponent = 0.0, gain = 0.0, rim = 0.0;
  float strength = uMaterial[1].y;
  if (strength > 0.0)
  {
    float roughness = clamp(uMaterial[1].z * roughnessScale, 0.0, 1.0);
    float gloss = 1.0 - roughness;
    exponent = 5.0 + 145.0 * gloss * gloss;
    float edge = 1.0 - clamp(abs(dot(geometric, v)), 0.0, 1.0);
    gain = strength * (0.055 + 1.28 * gloss * gloss);
    rim = uSkin > 0 ? edge * edge * min(strength, 0.22) * (0.24 + 0.46 * gloss) : 0.0;
    // Broad sky reflection on polished surfaces, including in cast shadow.
    float sky = smoothstep(-0.2, 0.7, reflect(-v, n).y);
    specular += uAmbientLight * (sky * gain * gloss * 0.67 * (1.0 - occlusion));
  }
)glsl";

    // Constant indices avoid dynamic reads of the light struct array on
    // common scenes. Bound shader growth and keep all remaining lights.
    constexpr std::size_t unrollLimit = 12;
    const auto direct = std::min( lights, unrollLimit );
    for ( std::size_t i = 0; i < direct; ++i )
    {
      const auto index = std::to_string( i );
      fragment.append( "  if (uLightCount > " )
          .append( index )
          .append( ") applyLight(uLights[" )
          .append( index )
          .append(
              "], n, geometric, v, exponent, gain, rim, diffuse, "
              "specular);\n" );
    }
    if ( lights > direct )
      fragment += "  for (int i = " + std::to_string( direct ) +
                  "; i < uLightCount; ++i)\n"
                  "    applyLight(uLights[i], n, geometric, v, exponent, gain, "
                  "rim, diffuse, specular);\n";

    fragment += R"glsl(
  vec3 radiance = surface.rgb * diffuse + specular;
  radiance *= 1.0 - 0.26 * occlusion;
  result = vec4(max(radiance, vec3(0.0)), surface.a);
  if (uPerspective)
  {
    float depth = length(worldPosition - uCameraPosition) / uHazeDistance;
    float mist = smoothstep(0.28, 1.0, depth);
    vec3 air = horizon(-v);
    if (depth > 0.65 && v.y < 0.0)
      air = mix(air, skyColor(-v), smoothstep(0.65, 1.0, depth));
    result.rgb = mix(result.rgb, air, mist);
  }
  result.rgb *= exposureScale;
}
)glsl";

    const auto program = linkProgram( vertex.c_str(), fragment.c_str() );
    glUniformBlockBinding( program, glGetUniformBlockIndex( program, "Skeleton" ), 0 );
    glDeleteProgram( m_program );
    m_program = program;
    m_uniforms.clear();
    m_shadowDirty = true;
    m_fixedDepthReady.fill( false );
    m_layerSlots = layers;
    m_textureBindings.resize( static_cast< std::size_t >( units - 1 ) );
    m_materialUnits.resize( layers * texturesPerLayer );
    m_materialParameters.resize( materialSize );
    // Uniform locations belong to the linked program, even after a resize.
    m_materialLocation = glGetUniformLocation( program, "uMaterial[0]" );
    m_lightUniforms.resize( lights );
    for ( std::size_t i = 0; i < lights; ++i )
    {
      const auto location = [ program, i ]( const char* field ) -> GLint
      {
        return glGetUniformLocation( program, lightUniform( i, field ).c_str() );
      };
      m_lightUniforms[ i ] = { .m_type = location( "type" ),
                               .m_position = location( "position" ),
                               .m_direction = location( "direction" ),
                               .m_color = location( "color" ),
                               .m_radius = location( "radius" ),
                               .m_cone = location( "cone" ),
                               .m_shadow = location( "shadow" ) };
    }
    m_shadowSlots = shadowMaps;
  }

  auto RendererRich::linkProgram( const char* vertex, const char* fragment ) -> GLuint
  {
    const auto vs = compileShader( GL_VERTEX_SHADER, vertex );
    GLuint fs{};

    try
    {
      fs = compileShader( GL_FRAGMENT_SHADER, fragment );
    }
    catch ( ... )
    {
      glDeleteShader( vs );

      throw;
    }

    const auto program = glCreateProgram();
    glAttachShader( program, vs );
    glAttachShader( program, fs );
    glLinkProgram( program );
    glDeleteShader( vs );
    glDeleteShader( fs );

    GLint linked{};
    glGetProgramiv( program, GL_LINK_STATUS, &linked );

    if ( linked == GL_FALSE )
    {
      std::array< char, 4096 > log{};
      glGetProgramInfoLog( program, static_cast< GLsizei >( log.size() ),
                           nullptr, log.data() );

      glDeleteProgram( program );
      throw std::runtime_error( std::string{ "Rich renderer shader: " } + log.data() );
    }

    return program;
  }

  auto RendererRich::releaseMesh( const MeshBuffers& buffers ) noexcept -> void
  {
    glDeleteVertexArrays( 1, &buffers.m_vao );
    glDeleteBuffers( 1, &buffers.m_vertexBuffer );
    glDeleteBuffers( 1, &buffers.m_indexBuffer );
  }

  auto RendererRich::setAssetReader(
      const engine::game::AssetReaderInterface& assetReader ) -> void
  {
    m_assetReader = &assetReader;
  }

  auto RendererRich::registerResource( AssetType type, AssetId id ) -> void
  {
    // Capture only draw metadata. Buffers and grouped texture arrays are
    // uploaded on first use, so off-screen geometry costs no GPU memory.
    if ( type != AssetType::Model )
      return;

    const auto& model = m_assetReader->model( id );
    auto [ entry, inserted ] = m_modelBuffers.try_emplace( id );
    if ( !inserted )
      return;
    auto& buffers = entry->second;
    buffers.m_center = model.localCenter();
    buffers.m_parts.reserve( model.data().m_parts.size() );
    for ( const auto& part : model.data().m_parts )
      buffers.m_parts.push_back(
          { .m_material = materialInfo( part.materialId() ),
            .m_boneIndex = part.boneIndex(),
            .m_meshBuffers = {} } );
  }

  auto RendererRich::unregisterResource( AssetType type, AssetId id ) -> void
  {
    // IDs may be reused with different geometry or cutout textures.
    m_fixedDepthReady.fill( false );
    m_shadowDirty = true;
    if ( type == AssetType::Model )
    {
      const auto entry = m_modelBuffers.find( id );
      if ( entry == m_modelBuffers.end() )
        return;
      for ( const auto& part : entry->second.m_parts )
        if ( part.m_meshBuffers.m_vao != 0 )
          releaseMesh( part.m_meshBuffers );
      m_modelBuffers.erase( entry );
    }
    else if ( type == AssetType::Texture )
    {
      for ( auto* pool : { &m_colorSlices, &m_rawSlices } )
      {
        const auto entry = pool->find( id );
        if ( entry == pool->end() )
          continue;
        const auto page = entry->second.m_page;
        pool->erase( entry );
        if ( --m_liveLayersByPage.at( page ) == 0 )
        {
          glDeleteTextures( 1, &page );
          m_liveLayersByPage.erase( page );
        }
      }
    }
  }

  auto RendererRich::release() noexcept -> void
  {
    if ( m_context <= 0 )
      return;

    if ( emscripten_webgl_make_context_current( m_context ) ==
         EMSCRIPTEN_RESULT_SUCCESS )
    {
      releaseMesh( m_boxBuffers );
      for ( const auto& entry : m_modelBuffers )
        for ( const auto& part : entry.second.m_parts )
          if ( part.m_meshBuffers.m_vao != 0 )
            releaseMesh( part.m_meshBuffers );

      for ( const auto& entry : m_liveLayersByPage )
        glDeleteTextures( 1, &entry.first );

      for ( const auto& text : m_texts )
        glDeleteTextures( 1, &text.m_texture );
      glDeleteTextures( 1, &m_whiteTexture );
      glDeleteTextures( 1, &m_shadowTexture );
      glDeleteTextures( 1, &m_dummyShadowTexture );
      glDeleteFramebuffers(
          static_cast< GLsizei >( m_shadowFramebuffers.size() ),
          m_shadowFramebuffers.data() );
      glDeleteSamplers( 1, &m_repeatSampler );
      glDeleteSamplers( 1, &m_clampSampler );
      glDeleteVertexArrays( 1, &m_screenVao );
      glDeleteBuffers( 1, &m_screenBuffer );
      glDeleteBuffers( 1, &m_boneBuffer );
      glDeleteTextures( 1, &m_insetTexture );
      glDeleteTextures( 1, &m_overviewColor );
      glDeleteTextures( 1, &m_overviewDepth );
      glDeleteFramebuffers( 1, &m_overviewFramebuffer );
      glDeleteProgram( m_overviewProgram );
      glDeleteProgram( m_effectProgram );
      glDeleteProgram( m_quad.m_program );
      glDeleteProgram( m_fill.m_program );
      releaseWorld();
      glDeleteProgram( m_displayProgram );
      glDeleteProgram( m_skyProgram );
      glDeleteProgram( m_wireProgram );
      glDeleteProgram( m_program );
    }

    emscripten_webgl_destroy_context( m_context );
    m_context = 0;
  }

  auto RendererRich::uniform( const char* name ) -> GLint
  {
    auto [ entry, inserted ] = m_uniforms.try_emplace( name, -1 );

    if ( inserted )
      entry->second = glGetUniformLocation( m_program, name );

    return entry->second;
  }

  auto RendererRich::bindAttributes() -> void
  {
    const auto stride = static_cast< GLsizei >( sizeof( engine::game::Vertex ) );

    glEnableVertexAttribArray( 0 );
    glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( engine::game::Vertex, m_position ) ) );

    glEnableVertexAttribArray( 1 );
    glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( engine::game::Vertex, m_normal ) ) );

    glEnableVertexAttribArray( 2 );
    glVertexAttribPointer( 2, 2, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( engine::game::Vertex, m_surfaceUv ) ) );

    glEnableVertexAttribArray( 3 );
    glVertexAttribPointer( 3, 4, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( engine::game::Vertex, m_color ) ) );

    glEnableVertexAttribArray( 4 );
    glVertexAttribPointer( 4, 2, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( engine::game::Vertex, m_maskUv ) ) );

    glEnableVertexAttribArray( 5 );
    glVertexAttribIPointer( 5, 4, GL_UNSIGNED_INT, stride,
                            std::bit_cast< const void* >( offsetof( engine::game::Vertex, m_joints ) ) );
    glEnableVertexAttribArray( 6 );
    glVertexAttribPointer( 6, 4, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast< const void* >( offsetof( engine::game::Vertex, m_weights ) ) );
  }

  auto RendererRich::uploadMesh( const engine::game::Mesh& mesh ) -> MeshBuffers
  {
    MeshBuffers buffers;
    glGenVertexArrays( 1, &buffers.m_vao );
    glGenBuffers( 1, &buffers.m_vertexBuffer );
    glGenBuffers( 1, &buffers.m_indexBuffer );

    glBindVertexArray( buffers.m_vao );
    glBindBuffer( GL_ARRAY_BUFFER, buffers.m_vertexBuffer );
    glBufferData( GL_ARRAY_BUFFER,
                  static_cast< GLsizeiptr >( mesh.m_vertices.size() *
                                             sizeof( engine::game::Vertex ) ),
                  mesh.m_vertices.data(), GL_STATIC_DRAW );

    glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, buffers.m_indexBuffer );
    // WebGL reserves the all-ones value for primitive restart. Keep
    // both the original index order and a wide path for larger meshes.
    const auto fitsShort = []( std::uint32_t index ) -> bool
    {
      return index < std::numeric_limits< GLushort >::max();
    };
    if ( std::ranges::all_of( mesh.m_indices, fitsShort ) )
    {
      const std::vector< GLushort > indices{ mesh.m_indices.begin(), mesh.m_indices.end() };
      glBufferData( GL_ELEMENT_ARRAY_BUFFER,
                    static_cast< GLsizeiptr >( indices.size() * sizeof( GLushort ) ),
                    indices.data(), GL_STATIC_DRAW );
      buffers.m_indexType = GL_UNSIGNED_SHORT;
    }
    else
      glBufferData( GL_ELEMENT_ARRAY_BUFFER,
                    static_cast< GLsizeiptr >( mesh.m_indices.size() * sizeof( GLuint ) ),
                    mesh.m_indices.data(), GL_STATIC_DRAW );

    bindAttributes();
    buffers.m_indexCount = static_cast< GLsizei >( mesh.m_indices.size() );

    if ( !mesh.m_vertices.empty() )
    {
      buffers.m_lower = mesh.m_vertices.front().m_position;
      buffers.m_upper = buffers.m_lower;

      for ( const auto& vertex : mesh.m_vertices )
      {
        buffers.m_lower = glm::min( buffers.m_lower, vertex.m_position );
        buffers.m_upper = glm::max( buffers.m_upper, vertex.m_position );
      }
    }
    return buffers;
  }

  // Pack each set of incoming RGBA8 textures by exact dimensions on a
  // cache miss. An existing array never needs to be resized or uploaded again.
  auto RendererRich::prepareTextureArrays( AssetId requestedTextureId,
                                           Texels usage ) -> void
  {
    using Group = std::tuple< GLsizei, GLsizei, Texels >;
    std::map< Group, std::vector< AssetId > > groups;
    const auto collect = [ & ]( AssetId id, Texels role ) -> void
    {
      if ( id == AssetId::None || !slices( role ).try_emplace( id ).second )
        return;
      const auto& texture = m_assetReader->texture( id );
      groups[ { texture.width(), texture.height(), role } ].push_back( id );
    };
    collect( requestedTextureId, usage );
    for ( const auto& particle : m_particles )
      collect( particle.m_instance.m_textureId, Texels::Color );
    for ( const auto& mark : m_decals )
      collect( mark->textureId(), Texels::Color );
    // Screen quads already have display-referred colours.
    for ( const auto& quad : m_screenQuads )
      collect( quad.m_textureId, Texels::Raw );
    for ( const auto& fill : m_fills ) collect( fill.m_maskId, Texels::Raw );
    for ( const auto& model : m_modelSubmissions )
      for ( const auto& part : m_modelBuffers.at( model.m_modelId ).m_parts )
      {
        const auto material = model.m_materialOverride.m_materialId == AssetId::None
                                  ? part.m_material
                                  : model.m_materialOverride;
        for ( const auto& layer : m_assetReader->materialData( material.m_materialId ).m_layers )
        {
          collect( layer.colorTextureId(), Texels::Color );
          collect( layer.normalTextureId(), Texels::Raw );
          collect( layer.blendMaskTextureId(), Texels::Raw );
        }
      }

    for ( const auto& [ size, textureIds ] : groups )
    {
      const auto [ width, height, role ] = size;
      const GLenum format = role == Texels::Color ? GL_SRGB8_ALPHA8 : GL_RGBA8;
      const auto edge = static_cast< unsigned >( std::max( width, height ) );
      const auto levels = static_cast< GLsizei >( std::bit_width( edge ) );
      // Limit the storage retained by one surviving layer. Large individual
      // textures remain at full resolution in their own array.
      constexpr std::size_t pagePixels = 4096U * 4096U;
      const auto maxSlices = std::clamp< std::size_t >(
          pagePixels / static_cast< std::size_t >( width ) / static_cast< std::size_t >( height ),
          1U, 64U );
      for ( std::size_t first = 0; first < textureIds.size(); )
      {
        const auto count = std::min( textureIds.size() - first, maxSlices );
        GLuint page{};
        glGenTextures( 1, &page );
        m_liveLayersByPage.emplace( page, count );
        glBindTexture( GL_TEXTURE_2D_ARRAY, page );
        glTexStorage3D( GL_TEXTURE_2D_ARRAY, levels, format, width, height,
                        static_cast< GLsizei >( count ) );
        for ( std::size_t i = 0; i < count; ++i )
        {
          const auto textureId = textureIds[ first + i ];
          glTexSubImage3D(
              GL_TEXTURE_2D_ARRAY, 0, 0, 0, static_cast< GLint >( i ), width,
              height, 1, GL_RGBA, GL_UNSIGNED_BYTE,
              m_assetReader->texture( textureId ).pixels().data() );
          slices( role ).at( textureId ) = {
              .m_page = page, .m_layerIndex = static_cast< float >( i ) };
        }
        glGenerateMipmap( GL_TEXTURE_2D_ARRAY );
        first += count;
      }
    }
  }

  auto RendererRich::bindTexture( AssetId textureId, GLuint unit, bool repeat,
                                  Texels usage ) -> float
  {
    auto& binding = m_textureBindings[ unit ];
    auto handle = m_whiteTexture;
    float slice = 0;
    if ( textureId != AssetId::None )
    {
      auto entry = slices( usage ).find( textureId );
      if ( entry == slices( usage ).end() )
      {
        glActiveTexture( GL_TEXTURE0 + unit );
        // Upload only on this unit so other cached bindings stay valid.
        prepareTextureArrays( textureId, usage );
        binding.m_texture = 0;
        entry = slices( usage ).find( textureId );
      }
      handle = entry->second.m_page;
      slice = entry->second.m_layerIndex;
    }
    if ( binding.m_texture != handle )
    {
      glActiveTexture( GL_TEXTURE0 + unit );
      glBindTexture( GL_TEXTURE_2D_ARRAY, handle );
      binding.m_texture = handle;
    }

    const auto sampler = repeat ? m_repeatSampler : m_clampSampler;
    if ( binding.m_sampler != sampler )
    {
      glBindSampler( unit, sampler );
      binding.m_sampler = sampler;
    }
    return slice;
  }

  auto RendererRich::recordPair( const engine::game::RenderStates& states )
      -> std::size_t
  {
    const auto pose = []( const engine::game::RenderState& state ) -> Pose
    {
      const auto& transform = state.m_transform;
      return { .m_position = transform.m_position,
               .m_orientation = transform.m_rotation,
               .m_opacity = state.m_appearance.m_opacity,
               .m_scale = transform.m_scale,
               .m_pivot = transform.m_pivot };
    };
    m_previousPoses.push_back( pose( states.m_previous ) );
    m_currentPoses.push_back( pose( states.m_current ) );
    if ( !states.m_path.empty() )
    {
      m_paths.emplace_back( states.m_path.begin(), states.m_path.end() );
      m_currentPoses.back().m_path = m_paths.size();
    }
    return m_currentPoses.size() - 1;
  }

  auto RendererRich::previousPose( std::size_t index ) const -> const Pose&
  {
    return m_previousPoses[ index ];
  }

  auto RendererRich::poseVariesWithinTick( std::size_t index ) const -> bool
  {
    const auto& old = previousPose( index );
    const auto& current = m_currentPoses[ index ];
    return current.m_path || old.m_pivot != current.m_pivot ||
           old.m_position != current.m_position ||
           old.m_orientation != current.m_orientation ||
           old.m_scale != current.m_scale || old.m_opacity != current.m_opacity;
  }

  auto RendererRich::presentationOpacity( std::size_t index ) const -> float
  {
    const auto current = m_currentPoses[ index ].m_opacity;
    const auto old = previousPose( index ).m_opacity;
    return current == old ? current
                          : glm::mix( old, current, m_interpolationAlpha );
  }

  auto RendererRich::presentationPosition( std::size_t index ) const -> glm::vec3
  {
    const auto& old = previousPose( index );
    const auto& current = m_currentPoses[ index ];
    if ( current.m_path )
      return worldCenter( attachmentPose( m_paths[ current.m_path - 1 ],
                                          m_interpolationAlpha ) );
    if ( current.m_pivot != glm::vec3{} || old.m_pivot != glm::vec3{} )
    {
      const auto t = m_interpolationAlpha;
      return glm::mix( old.m_position, current.m_position, t ) -
             presentationOrientation( index ) *
                 ( glm::mix( old.m_scale, current.m_scale, t ) *
                   glm::mix( old.m_pivot, current.m_pivot, t ) );
    }
    if ( m_interpolationAlpha >= 1.0F || old.m_position == current.m_position )
      return current.m_position;
    if ( m_interpolationAlpha <= 0.0F )
      return old.m_position;
    return glm::mix( old.m_position, current.m_position, m_interpolationAlpha );
  }

  auto RendererRich::presentationOrientation( std::size_t index ) const -> glm::quat
  {
    const auto& old = previousPose( index );
    const auto& current = m_currentPoses[ index ];
    if ( current.m_path )
      return attachmentPose( m_paths[ current.m_path - 1 ],
                             m_interpolationAlpha )
          .m_rotation;
    if ( m_interpolationAlpha >= 1.0F || old.m_orientation == current.m_orientation )
      return current.m_orientation;
    if ( m_interpolationAlpha <= 0.0F )
      return old.m_orientation;
    return glm::slerp( old.m_orientation, current.m_orientation, m_interpolationAlpha );
  }

  auto RendererRich::entityTransform( std::size_t index ) const -> glm::mat4
  {
    if ( const auto path = m_currentPoses[ index ].m_path )
    {
      const auto pose =
          attachmentPose( m_paths[ path - 1 ], m_interpolationAlpha );
      auto matrix = glm::mat4_cast( pose.m_rotation );
      matrix[ 3 ] = glm::vec4{ worldCenter( pose ), 1.F };
      return glm::scale( matrix, pose.m_scale );
    }
    auto matrix = glm::mat4_cast( presentationOrientation( index ) );
    matrix[ 3 ] = glm::vec4{ presentationPosition( index ), 1.0F };
    const auto scale = glm::mix( previousPose( index ).m_scale, m_currentPoses[ index ].m_scale,
                                 m_interpolationAlpha );
    return scale == glm::vec3{ 1.F } ? matrix : glm::scale( matrix, scale );
  }

  auto RendererRich::cameraView( std::size_t index ) const -> glm::mat4
  {
    // Camera submissions store optical view orientation, not entity Euler angles.
    return glm::translate( glm::mat4_cast( presentationOrientation( index ) ),
                           -presentationPosition( index ) );
  }

  auto RendererRich::drawMesh(
      const MeshBuffers& buffers, const glm::mat4& matrix, const glm::mat4& mvp ) -> void
  {
    glUniformMatrix4fv( uniform( "uMatrix[0]" ), 1, GL_FALSE, glm::value_ptr( mvp ) );
    glUniformMatrix4fv( uniform( "uModel[0]" ), 1, GL_FALSE,
                        glm::value_ptr( matrix ) );

    glBindVertexArray( buffers.m_vao );
    glDrawElements( GL_TRIANGLES, buffers.m_indexCount, buffers.m_indexType, nullptr );
  }

  auto RendererRich::resetMaterialUnits() -> void
  {
    // All unused samplers must refer to a complete texture, even in a scene
    // containing only untextured models. The last hardware unit is for shadows.
    bindTexture( AssetId::None, 0, false, Texels::Raw );
    std::ranges::fill( m_materialUnits, 0 );
    glUniform1iv( uniform( "uMaps[0]" ),
                  static_cast< GLsizei >( m_materialUnits.size() ),
                  m_materialUnits.data() );
    m_materialSerial = 0;
  }

  auto RendererRich::bindMaterialTexture( AssetId textureId, GLuint slot,
                                          bool repeat, Texels usage ) -> float
  {
    const auto slice = slices( usage ).find( textureId );
    const auto sampler = repeat ? m_repeatSampler : m_clampSampler;
    const auto page = textureId == AssetId::None       ? m_whiteTexture
                      : slice == slices( usage ).end() ? 0U
                                                       : slice->second.m_page;

    // Share a page across material layers only if the sampler also matches.
    // The program's unit budget guarantees a spare or older slot on a miss.
    std::size_t oldest = 0;
    for ( std::size_t i = 0; i < m_textureBindings.size(); ++i )
    {
      auto& binding = m_textureBindings[ i ];
      if ( page != 0 && binding.m_texture == page &&
           binding.m_sampler == sampler )
      {
        binding.m_lastUse = m_materialSerial;
        m_materialUnits[ slot ] = static_cast< GLint >( i );
        return textureId == AssetId::None ? 0.0F : slice->second.m_layerIndex;
      }
      if ( binding.m_lastUse < m_textureBindings[ oldest ].m_lastUse )
        oldest = i;
    }
    m_textureBindings[ oldest ].m_lastUse = m_materialSerial;
    m_materialUnits[ slot ] = static_cast< GLint >( oldest );
    return bindTexture( textureId, static_cast< GLuint >( oldest ), repeat,
                        usage );
  }

  auto RendererRich::bindPlainMaterial() -> void
  {
    constexpr std::array header{ glm::vec4{ 1.0F }, glm::vec4{ 0.0F } };
    glUniform4fv( m_materialLocation,
                  static_cast< GLsizei >( header.size() ),
                  glm::value_ptr( header.front() ) );
  }

  auto RendererRich::bindMaterial( const engine::game::Material::Data& material,
                                   bool shadowPass ) -> void
  {
    // Opaque shadow casters only need depth, not material samples.
    if ( shadowPass && material.m_alphaMode == engine::game::AlphaMode::Opaque )
    {
      bindPlainMaterial();
      return;
    }

    const auto cutoff = material.m_alphaMode == engine::game::AlphaMode::Mask
                            ? material.m_alphaCutoff
                            : 0.0F;
    m_materialParameters[ 0 ] = material.m_color;
    m_materialParameters[ 1 ] = {
        cutoff, material.m_specularStrength, material.m_roughness,
        static_cast< float >( material.m_layers.size() ) };

    ++m_materialSerial;
    for ( std::size_t i = 0; i < material.m_layers.size(); ++i )
    {
      const auto& layer = material.m_layers[ i ];
      const auto unit = static_cast< GLuint >( i ) * texturesPerLayer;
      const bool repeat =
          layer.surfaceWrap() == engine::game::TextureWrap::Repeat;

      const auto color =
          layer.colorTextureId() == AssetId::None
              ? -1.0F
              : bindMaterialTexture( layer.colorTextureId(), unit, repeat,
                                     Texels::Color );
      const auto normal =
          !shadowPass && layer.normalTextureId() != AssetId::None
              ? bindMaterialTexture( layer.normalTextureId(), unit + 1U, repeat,
                                     Texels::Raw )
              : -1.0F;
      const auto mask =
          layer.blendMaskTextureId() != AssetId::None
              ? bindMaterialTexture(
                    layer.blendMaskTextureId(), unit + 2U,
                    layer.blendMaskWrap() == engine::game::TextureWrap::Repeat,
                    Texels::Raw )
              : -1.0F;
      const auto offset = materialHeaderSize + vectorsPerLayer * i;
      m_materialParameters[ offset ] = { color, normal, mask,
                                         layer.blendWeight() };
      m_materialParameters[ offset + 1 ] = { layer.normalScale(), 0, 0, 0 };
    }

    if ( !material.m_layers.empty() )
      glUniform1iv(
          uniform( "uMaps[0]" ),
          static_cast< GLsizei >( material.m_layers.size() * texturesPerLayer ),
          m_materialUnits.data() );
    const auto count =
        materialHeaderSize + vectorsPerLayer * material.m_layers.size();
    glUniform4fv( m_materialLocation, static_cast< GLsizei >( count ),
                  glm::value_ptr( m_materialParameters.front() ) );
  }

  auto RendererRich::drawBoxes() -> void
  {
    engine::game::Material::Data material;

    for ( const auto& submission : m_boxes )
    {
      const auto dimensions = submission.m_dimensions;

      if ( dimensions.x <= 0.0F || dimensions.y <= 0.0F ||
           dimensions.z <= 0.0F )
        continue;

      material.m_color = glm::vec4{ submission.m_color, presentationOpacity( submission.m_poseIndex ) };
      const auto matrix = glm::scale( entityTransform( submission.m_poseIndex ), dimensions );
      const auto mvp = m_viewProjection * matrix;
      const auto& buffers = m_boxBuffers;
      if ( intersectsClip( buffers.m_lower, buffers.m_upper, mvp ) )
      {
        bindMaterial( material, false );
        drawMesh( buffers, matrix, mvp );
      }
    }

  }

  auto RendererRich::drawCollisionMeshes( int width, int height ) -> void
  {
    if ( !m_wireProgram )
    {
      constexpr auto vertex = R"(#version 300 es
uniform mat4 uMatrix;
uniform mat4 uViewProjection;
uniform vec2 uViewport;
uniform highp int uColorCount;
out vec3 vWorld;
flat out vec2 vStart;
flat out vec2 vStep;
void main() {
  // Eight vertices per axis, two endpoints per parallel edge.
  int i = gl_VertexID;
  vec3 p = vec3(i & 1, (i >> 1) & 1, (i >> 2) & 1) - 0.5;
  vec4 world = uMatrix * vec4(i < 8 ? p : i < 16 ? p.zxy : p.yzx, 1.0);
  vWorld = world.xyz;
  gl_Position = uViewProjection * world;
  if (uColorCount > 1) {
    // Measure along the projected edge, even for vertical or diagonal lines.
    vec4 axis = uViewProjection * uMatrix[i / 8];
    vec4 a = gl_Position - float(i & 1) * axis;
    vec4 b = a + axis;
    if (a.w <= 0.0) { vec4 tmp = a; a = b; b = tmp; }
    vStart = (a.xy / max(a.w, 0.0001) + 1.0) * 0.5 * uViewport;
    vec2 edge = (b.xy / max(b.w, 0.0001) + 1.0) * 0.5 * uViewport - vStart;
    float pixels = max(length(edge), 1.0);
    // Short edges still get one full sequence of colours.
    vStep = edge / pixels / min(10.0, pixels / float(uColorCount));
  }
})";
      constexpr auto fragment = R"(#version 300 es
precision highp float;
uniform vec4 uColors[4];
uniform highp int uColorCount;
out vec4 color;
in vec3 vWorld;
flat in vec2 vStart;
flat in vec2 vStep;
uniform vec4 uRange;
void main() {
  float fade = uRange.w > 0.0
      ? 1.0 - smoothstep(0.35, 1.0, distance(vWorld, uRange.xyz) / uRange.w)
      : 1.0;
  int index = 0;
  if (uColorCount > 1)
    index = int(max(0.0, dot(gl_FragCoord.xy - vStart, vStep))) % uColorCount;
  color = uColors[index];
  color.a *= fade;
})";
      m_wireProgram = linkProgram( vertex, fragment );
      m_wireMatrix = glGetUniformLocation( m_wireProgram, "uMatrix" );
      m_wireViewProjection = glGetUniformLocation( m_wireProgram, "uViewProjection" );
      m_wireRange = glGetUniformLocation( m_wireProgram, "uRange" );
      m_wireViewport = glGetUniformLocation( m_wireProgram, "uViewport" );
      m_wireColors = glGetUniformLocation( m_wireProgram, "uColors[0]" );
      m_wireColorCount = glGetUniformLocation( m_wireProgram, "uColorCount" );
    }
    glUseProgram( m_wireProgram );
    glUniform2f( m_wireViewport, static_cast< float >( width ), static_cast< float >( height ) );
    glUniformMatrix4fv( m_wireViewProjection, 1, GL_FALSE, glm::value_ptr( m_viewProjection ) );
    glUniform4fv( m_wireRange, 1, glm::value_ptr(
        glm::vec4{ m_collisionDebugCenter, m_collisionDebugRadius } ) );
    glBindVertexArray( 0 );
    glDisable( GL_DEPTH_TEST );
    glEnable( GL_BLEND );
    glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
    struct Outline
    {
      glm::mat4 m_world;
      std::array< glm::vec4, 4 > m_colors;
      std::uint8_t m_count;
    };
    std::vector< Outline > outlines;
    constexpr glm::vec4 meshColor{ .86F, .34F, 1.F, .95F };
    std::size_t boundsCount{};
    const auto wire = [ & ]( const glm::mat4& matrix, glm::vec3 size,
                             glm::vec4 color ) -> void
    {
      if ( size == glm::vec3{} )
        return;
      const auto world = glm::scale( matrix, size );
      // Compare only with this entity's three bounds. Mesh pieces all
      // share one colour and never need pairwise comparisons.
      for ( auto& outline : std::span{ outlines }.first( boundsCount ) )
        if ( outline.m_world == world )
        {
          if ( outline.m_colors[ outline.m_count - 1U ] != color )
            outline.m_colors[ outline.m_count++ ] = color;
          return;
        }
      outlines.push_back( { .m_world = world, .m_colors = { color }, .m_count = 1 } );
      if ( color != meshColor )
        ++boundsCount;
    };
    const auto bounds = [ & ]( const glm::mat4& model, glm::vec3 offset, glm::vec3 maximum,
                               glm::vec3 natural, glm::vec3 current ) -> void
    {
      if ( m_collisionDebug.m_maximum )
        wire( glm::translate( model, offset ), maximum, { 1.F, .12F, .08F, .62F } );
      if ( m_collisionDebug.m_natural )
        wire( model, natural, { .1F, .48F, 1.F, .8F } );
      if ( m_collisionDebug.m_current )
        wire( model, current, { .12F, 1.F, .43F, .75F } );
    };
    const auto flush = [ & ]() -> void
    {
      for ( const auto& outline : outlines )
      {
        const auto mvp = m_viewProjection * outline.m_world;
        if ( !intersectsClip( glm::vec3{ -.5F }, glm::vec3{ .5F }, mvp ) )
          continue;
        glUniformMatrix4fv( m_wireMatrix, 1, GL_FALSE, glm::value_ptr( outline.m_world ) );
        glUniform4fv( m_wireColors, outline.m_count, glm::value_ptr( outline.m_colors.front() ) );
        glUniform1i( m_wireColorCount, outline.m_count );
        glDrawArrays( GL_LINES, 0, 24 );
      }
      outlines.clear();
      boundsCount = 0;
    };
    for ( const auto& submission : m_debugSubmissions )
    {
      const auto& state = submission.m_current;
      const auto& pose = state.m_transform;
      const auto* asset = submission.m_model;
      const auto size = submission.m_dimensions;
      auto model = glm::scale( glm::mat4_cast( pose.m_rotation ), pose.m_scale );
      model[ 3 ] = glm::vec4{ worldCenter( pose ), 1.F };
      bounds( model, asset ? asset->maxDimensionsOffset() : glm::vec3{},
              asset ? asset->maxDimensions() : size,
              asset ? asset->naturalDimensions() : size, size );
      if ( m_collisionDebug.m_mesh )
        for ( const auto& shape : state.m_geometry.m_collisionMesh )
        {
          const auto box = engine::game::worldOrientedBox( state, shape );
          glm::mat4 matrix{ glm::mat3{ box.m_axes[ 0 ], box.m_axes[ 1 ], box.m_axes[ 2 ] } };
          matrix[ 3 ] = glm::vec4{ box.m_center, 1.F };
          wire( matrix, 2.F * box.m_halfExtent, meshColor );
        }
      flush();
    }
    glDisable( GL_BLEND );
    glEnable( GL_DEPTH_TEST );
    glUseProgram( m_program );
  }

  auto RendererRich::beginTick() -> void
  {
    m_overviewActive = false;
    m_previousPoses.clear();
    m_currentPoses.clear();
    m_paths.clear();
    m_skinCount = 0;
    m_shadowDirty = true;
    m_cameras.clear();
    m_boxes.clear();
    m_debugSubmissions.clear();
    m_collisionDebugRadius = 0.F;
    m_lights.clear();
    m_previousParticles.swap( m_particles );
    m_particles.clear();
    m_decals.clear();
    m_modelSubmissions.clear();
    m_captureInset = m_repeatedInset && m_insetFrames > 1;
    m_repeatedInset = m_insetFrames > 1;
    m_insetFrames = 0;
    m_insetCached = false;
    m_insetCamera.reset();
    m_submittingInset = false;
    m_screenQuads.clear();
    m_fills.clear();
    m_textCount = 0;
  }

  auto RendererRich::endTick() -> void
  {
    while ( m_texts.size() > m_textCount )
    {
      glDeleteTextures( 1, &m_texts.back().m_texture );
      m_texts.pop_back();
    }
    if ( m_overviewActive )
      return;
    m_overviewExpires = 0;
    if ( m_cameras.empty() ||
         m_cameras.back().m_squareProjection[ 3 ][ 3 ] != 0.F )
      return;

    // Avoid preparing every distant model again for each interpolated frame.
    // The full map and the inset have their own projection. Include both
    // endpoints of the relative motion in the conservative distance bound.
    const auto camera = m_cameras.back().m_poseIndex;
    const auto eye = m_currentPoses[ camera ].m_position;
    const auto oldEye = previousPose( camera ).m_position;
    const auto end = m_insetCamera
                         ? m_modelSubmissions.begin() +
                               static_cast< std::ptrdiff_t >( m_insetStart )
                         : m_modelSubmissions.end();
    const auto kept = std::remove_if(
        m_modelSubmissions.begin(), end,
        [ & ]( const ModelSubmission& model ) -> bool
        {
          const auto& now = m_currentPoses[ model.m_poseIndex ];
          const auto& old = previousPose( model.m_poseIndex );
          const auto scale =
              glm::max( glm::abs( now.m_scale ), glm::abs( old.m_scale ) );
          const auto extent =
              scale * ( glm::abs( model.m_maxDimensionsOffset ) +
                        .5F * model.m_maxDimensions );
          const auto delta = now.m_position - eye;
          const auto travel = delta - ( old.m_position - oldEye );
          return glm::length( delta ) >
                 hazeDistance + glm::length( extent ) + glm::length( travel );
        } );
    m_insetStart =
        static_cast< std::size_t >( kept - m_modelSubmissions.begin() );
    if ( kept == end )
      return;
    m_modelSubmissions.erase( kept, end );

    // Pack the surviving rigs once per tick, before deciding which uploads
    // fit in the uniform block. The inset is an unfiltered suffix.
    const auto insetBones = m_insetCamera ? m_skinCount - m_insetBoneStart : 0U;
    m_skinCount = 0;
    for ( const auto& model : m_modelSubmissions )
    {
      auto& pose = m_currentPoses[ model.m_poseIndex ];
      pose.m_boneOffset = m_skinCount;
      m_skinCount += pose.m_boneCount;
    }
    m_insetBoneStart = m_skinCount - insetBones;
  }

  auto RendererRich::setPerformanceMetrics( const engine::renderer::PerformanceMetrics& metrics ) -> void
  {
    m_performanceMetrics = metrics;
    m_metricsVertexCount = 0;
  }

  auto RendererRich::beginOverview( const engine::game::CameraView& camera,
                                    glm::vec4 rect ) -> Overview
  {
    const auto projection = camera.projectionMatrix( 1.F );
    if ( !m_cameras.empty() || m_overviewActive || projection[ 3 ][ 3 ] == 0 ||
         rect.z <= 0 || rect.w <= 0 )
      return Overview::Unavailable;
    m_overviewRect = rect;
    const auto viewProjection = projection * camera.viewMatrix();
    if ( m_overviewProjection == viewProjection &&
         emscripten_get_now() < m_overviewExpires )
    {
      m_overviewActive = true;
      return Overview::Cached;
    }

    m_overviewProjection = viewProjection;
    m_overviewExpires = 0;
    // Omit fine detail below seven texels at the overview scale.
    m_detailThreshold = 14.F / ( projection[ 1 ][ 1 ] * overviewSize );
    const Pose pose{ .m_position = camera.position(),
                     .m_orientation = glm::quat_cast( glm::mat3{ camera.viewMatrix() } ) };
    m_cameras.push_back( { .m_squareProjection = projection,
                           .m_poseIndex = m_currentPoses.size() } );
    m_previousPoses.push_back( pose );
    m_currentPoses.push_back( pose );
    m_overviewActive = true;
    return Overview::RequestModels;
  }

  auto RendererRich::prepareOverview() -> void
  {
    constexpr auto vertex = R"glsl(#version 300 es
out vec2 uv;
void main()
{
  uv = vec2(gl_VertexID == 1 ? 2 : 0, gl_VertexID == 2 ? 2 : 0);
  gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";
    constexpr auto fragment = R"glsl(#version 300 es
precision highp float;
uniform highp sampler2D uSurface;
uniform highp sampler2D uDepth;
uniform vec4 uRect;
uniform vec2 uElevation;
in vec2 uv;
out vec4 result;

float grain(vec2 p)
{
  vec3 v = fract(vec3(p.xyx) * vec3(0.1031,0.1030,0.0973));
  v += dot(v, v.yzx + 33.33);
  return fract((v.x + v.y) * v.z);
}
float stroke(float d, float w)
{
  return 1.0 - smoothstep(w, w+1.0, abs(d));
}
void main()
{
  vec2 p = (uv - uRect.xy) / uRect.zw;
  vec2 q = (p - 0.5) * 768.0;
  float edge = max(abs(q.x),abs(q.y)) - 384.0;
  float speckle = grain(floor(q)) - 0.5;
  float grid = min(abs(fract(p.x * 10.0) - 0.5), abs(fract(p.y * 10.0) - 0.5));
  vec3 ink = vec3(0.112,0.098,0.073);
  vec3 brass = vec3(0.86,0.63,0.34);
  vec3 col;
  if (edge < 0.0)
  {
    vec3 surface = texture(uSurface,p).rgb;
    float height = (texture(uDepth,p).r - uElevation.x) * uElevation.y;
    vec4 depth = vec4(textureOffset(uDepth,p,ivec2(-1,0)).r,textureOffset(uDepth,p,ivec2(1,0)).r,
                      textureOffset(uDepth,p,ivec2(0,1)).r,textureOffset(uDepth,p,ivec2(0,-1)).r);
    vec4 delta = (depth - uElevation.x) * uElevation.y - height;
    float contour = smoothstep(0.5,2.0,max(max(delta.x,delta.y),max(delta.z,delta.w)));
    float path = smoothstep(0.035,0.070,surface.r-surface.g);
    // Reserve rust-coloured hatching for broad, continuous raised surfaces.
    vec4 slopes = abs(delta);
    float variation = max(max(slopes.x,slopes.y),max(slopes.z,slopes.w));
    float solid = (1.0 - smoothstep(0.35,0.85,variation)) * smoothstep(0.8,1.8,height);
    float hatch = step(0.68,fract((q.x + q.y) / 4.0));
    vec3 paper = mix(vec3(0.64,0.57,0.40),vec3(1.0,0.88,0.66),path);
    vec3 pigment = mix(vec3(0.28,0.34,0.20),vec3(0.83,0.30,0.10),solid);
    col = mix(paper,pigment * (1.0 - 0.29*hatch),smoothstep(0.12,0.45,height));
    col = mix(col,ink,contour * 0.68);
    col *= 1.0 + 0.43*(surface.r-0.27) - 0.15*stroke(grid*76.8,0.0);
    // Creases and edge wear stay fixed relative to the paper.
    vec2 fold = fract(p*vec2(4.0,2.0));
    col *= 1.0 - 0.18*pow(1.0 + edge / 384.0, 5.0)
         + 0.07*(exp(-fold.x*40.0) - exp((fold.x-1.0)*40.0))
         + 0.05*(exp(-fold.y*70.0) - exp((fold.y-1.0)*70.0));
  }
  else
  {
    col = vec3(0.18,0.145,0.11) - 0.08*smoothstep(0.0,320.0,edge);
    col += 0.04*stroke(grid*76.8,0.0);
    float along = abs(q.x) > abs(q.y) ? q.y : q.x;
    float tick = abs(fract(along / 15.36 + 0.5)-0.5);
    float major = abs(fract(along / 76.8 + 0.5)-0.5);
    float markings = stroke(tick*15.36,0.15)*step(edge,6.0) + stroke(major*76.8,0.8)*step(edge,12.0);
    col = mix(col,brass,min(1.0,markings+stroke(edge,1.0)+stroke(edge-15.0,0.5)+stroke(edge-20.0,0.0)));
    // A compass rose in the margin of wide layouts.
    if (uRect.z < 0.75 && q.x < -410.0)
    {
      vec2 r = q + vec2(384.0/uRect.z * 0.5 + 197.0, -259.0);
      vec2 a = abs(r);
      float ring = length(r);
      col = mix(col,brass,0.72*max(stroke(ring-40.0,0.3),stroke(ring-34.0,0.0)));
      if (min(a.x + a.y * 0.21,a.y + a.x * 0.26) < 10.5)
        col = (r.x*r.y < 0.0 ? 1.0 : 0.57) * (r.y > a.x ? vec3(1.0,0.37,0.15) : brass);
      if (abs(r.y-62.0)<7.0 && (stroke(a.x-4.0,0.6)>0.5 || (a.x<4.0 && abs(r.x+0.64*(r.y-62.0))<1.0)))
        col = brass;
    }
  }
  col += speckle * 0.095 + 0.03*(grain(floor(q/5.0))-0.5);
  result = vec4(col,1.0);
}
)glsl";
    m_overviewProgram = linkProgram( vertex, fragment );
    glUseProgram( m_overviewProgram );
    m_overviewBounds = glGetUniformLocation( m_overviewProgram, "uRect" );
    m_overviewElevation =
        glGetUniformLocation( m_overviewProgram, "uElevation" );
    glUniform1i( glGetUniformLocation( m_overviewProgram, "uSurface" ), 0 );
    glUniform1i( glGetUniformLocation( m_overviewProgram, "uDepth" ), 1 );
    glGenFramebuffers( 1, &m_overviewFramebuffer );
    glBindFramebuffer( GL_FRAMEBUFFER, m_overviewFramebuffer );
    const auto attach = []( GLuint& texture, GLenum format,
                            GLenum attachment ) -> void
    {
      glGenTextures( 1, &texture );
      glBindTexture( GL_TEXTURE_2D, texture );
      glTexStorage2D( GL_TEXTURE_2D, 1, format, overviewSize, overviewSize );
      glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
      glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
      glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
      glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
      glFramebufferTexture2D( GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D,
                              texture, 0 );
    };
    attach( m_overviewColor, GL_RGBA8, GL_COLOR_ATTACHMENT0 );
    attach( m_overviewDepth, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT );
    if ( glCheckFramebufferStatus( GL_FRAMEBUFFER ) != GL_FRAMEBUFFER_COMPLETE )
      throw std::runtime_error( "Incomplete overview framebuffer" );
    glBindTexture( GL_TEXTURE_2D, 0 );
  }

  auto RendererRich::drawOverview( int width, int height ) -> void
  {
    if ( !m_overviewProgram )
      prepareOverview();
    if ( m_overviewExpires == 0 )
    {
      // Only the raster survives the tick. A stationary camera needs
      // infrequent scene refreshes, while screen overlays stay responsive.
      drawScene( m_cameras.back(), overviewSize, overviewSize );
      m_overviewExpires = emscripten_get_now() + 500.0;
    }
    glBindFramebuffer( GL_FRAMEBUFFER, 0 );
    glViewport( 0, 0, width, height );
    glDisable( GL_DEPTH_TEST );
    glDisable( GL_BLEND );
    glUseProgram( m_overviewProgram );
    const auto& rect = m_overviewRect;
    glUniform4f( m_overviewBounds, rect.x, 1.F - rect.y - rect.w, rect.z,
                 rect.w );
    // Convert window depth back into distance above the origin plane.
    const auto& matrix = m_overviewProjection;
    glUniform2f(
        m_overviewElevation, .5F * ( matrix[ 3 ][ 2 ] + 1.F ),
        -2.F / glm::length( glm::vec3{ matrix[ 0 ][ 2 ], matrix[ 1 ][ 2 ],
                                       matrix[ 2 ][ 2 ] } ) );
    glActiveTexture( GL_TEXTURE0 );
    glBindSampler( 0, 0 );
    glBindTexture( GL_TEXTURE_2D, m_overviewColor );
    glActiveTexture( GL_TEXTURE1 );
    glBindSampler( 1, 0 );
    glBindTexture( GL_TEXTURE_2D, m_overviewDepth );
    glBindVertexArray( 0 );
    glDrawArrays( GL_TRIANGLES, 0, 3 );
    std::ranges::fill( m_textureBindings, TextureBinding{} );
  }

  auto RendererRich::cacheInset( int x, int y, int width, int height ) -> void
  {
    glActiveTexture( GL_TEXTURE0 );
    if ( width != m_insetWidth || height != m_insetHeight )
    {
      glDeleteTextures( 1, &m_insetTexture );
      glGenTextures( 1, &m_insetTexture );
      glBindTexture( GL_TEXTURE_2D_ARRAY, m_insetTexture );
      // The default framebuffer has no alpha channel. Copy its resolved
      // RGB pixels without a CPU readback or a second scene framebuffer.
      glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_RGB8, width, height, 1 );
      glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
      glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
      m_insetWidth = width;
      m_insetHeight = height;
    }
    else
      glBindTexture( GL_TEXTURE_2D_ARRAY, m_insetTexture );
    m_textureBindings.front().m_texture = 0;
    glCopyTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, x, y, width, height );
    m_insetCached = true;
  }

  auto RendererRich::drawCachedInset() -> void
  {
    glDisable( GL_DEPTH_TEST );
    glDisable( GL_BLEND );
    glBindVertexArray( 0 );
    glActiveTexture( GL_TEXTURE0 );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_insetTexture );
    glBindSampler( 0, 0 );
    m_textureBindings.front() = {};
    glUseProgram( m_quad.m_program );
    glUniform4f( m_quad.m_rect, 0.F, 0.F, 1.F, 1.F );
    // The framebuffer copy uses a bottom-left origin.
    glUniform4f( m_quad.m_rotation, 1.F, 0.F, 0.F, -1.F );
    glUniform4f( m_quad.m_color, 1.F, 1.F, 1.F, 1.F );
    glUniform1f( m_quad.m_slice, 0.F );
    glDrawArrays( GL_TRIANGLE_STRIP, 0, 4 );
    glUseProgram( m_program );
  }

  auto RendererRich::beginInset( const engine::game::CameraView& camera,
                                 glm::vec4 rect ) -> bool
  {
    if ( m_insetCamera || m_cameras.empty() || rect.z <= 0 || rect.w <= 0 )
      return false;
    m_insetRect = rect;
    m_insetCamera = camera;
    m_insetStart = m_modelSubmissions.size();
    m_insetBoneStart = m_skinCount;
    // Reject details smaller than two pixels in an orthographic inset.
    int width{}, height{};
    emscripten_get_canvas_element_size( "#canvas", &width, &height );
    const auto projection = camera.projectionMatrix( 1.F );
    m_detailThreshold = projection[ 3 ][ 3 ] != 0 && height > 0
                            ? 4.F / ( projection[ 1 ][ 1 ] * rect.w *
                                      static_cast< float >( height ) )
                            : 0.F;
    m_insetProjection =
        camera.projectionMatrix(
            height > 0 ? rect.z * static_cast< float >( width ) /
                             ( rect.w * static_cast< float >( height ) )
                       : 1.F ) *
        camera.viewMatrix();
    m_submittingInset = true;
    return true;
  }

  auto RendererRich::endInset() -> void
  {
    m_submittingInset = false;
  }

  auto RendererRich::pushCamera( const glm::mat4& squareProjection,
                                   const engine::game::RenderStates& states ) -> void
  {
    if ( modelsOnly() )
      return;
    const auto index = recordPair( states );
    auto& current = m_currentPoses[ index ];
    auto& previous = m_previousPoses[ index ];
    // Turn the camera's local +Z forward into the view space -Z axis.
    constexpr glm::quat flip{ 0.F, 0.F, 1.F, 0.F };
    current.m_orientation = flip * glm::conjugate( current.m_orientation );
    previous.m_orientation = flip * glm::conjugate( previous.m_orientation );
    m_cameras.push_back( { .m_squareProjection = squareProjection, .m_poseIndex = index } );
  }

  auto RendererRich::pushLight( const engine::game::LightSettings& light,
                                  const engine::game::RenderStates& states ) -> void
  {
    if ( modelsOnly() )
      return;
    m_lights.push_back( { .m_light = light, .m_poseIndex = recordPair( states ) } );
  }

  auto RendererRich::pushModel( const engine::game::Model& model,
                                  const engine::game::RenderStates& states ) -> void
  {
    const auto previous = states.m_previous.m_bones;
    const auto current = states.m_current.m_bones;
    if ( m_overviewActive && ( !previous.empty() || !current.empty() ) )
      return;
    if ( modelsOnly() &&
         glm::length( states.m_current.m_transform.m_scale * model.maxDimensions() ) <
             m_detailThreshold )
      return;
    if ( m_submittingInset )
    {
      const auto& a = states.m_previous.m_transform;
      const auto& b = states.m_current.m_transform;
      const auto scale =
          glm::max( glm::abs( a.m_scale ), glm::abs( b.m_scale ) );
      const auto size = scale * ( glm::abs( model.maxDimensionsOffset() ) +
                                  .5F * model.maxDimensions() );
      const glm::vec3 radius{ glm::length( size ) };
      if ( !intersectsClip(
               glm::min( worldCenter( a ), worldCenter( b ) ) - radius,
               glm::max( worldCenter( a ), worldCenter( b ) ) + radius,
               m_insetProjection ) )
        return;
    }
    const auto count = model.data().m_bones.size();
    if ( ( !previous.empty() && previous.size() != count ) ||
         ( !current.empty() && current.size() != count ) )
      throw std::invalid_argument( "Pose does not match model skeleton" );
    const auto size = std::max( previous.size(), current.size() );
    if ( size > m_boneCapacity )
      throw std::runtime_error( "Skeleton exceeds WebGL2 uniform block size" );

    const auto index = recordPair( states );
    auto& pose = m_currentPoses[ index ];
    pose.m_boneCount = size;
    pose.m_boneOffset = m_skinCount;
    m_skinCount += size;
    const auto& material = states.m_current.m_appearance.m_materialOverride;
    m_modelSubmissions.push_back(
        { .m_modelId = model.id(),
          .m_materialOverride =
              materialInfo( material ? material->id() : AssetId::None ),
          .m_poseIndex = index,
          .m_maxDimensions = model.maxDimensions(),
          .m_maxDimensionsOffset = model.maxDimensionsOffset(),
          .m_castsShadow = states.m_current.m_appearance.m_castsShadow,
          .m_previousBones = previous,
          .m_currentBones = current } );
  }

  auto RendererRich::pushDebug( const engine::game::RenderState& current,
                                  const engine::game::Model* model ) -> void
  {
    if ( modelsOnly() ||
         !engine::renderer::anyEnabled( m_collisionDebug ) ||
         current.m_appearance.m_opacity <= 0.F )
      return;
    const auto& geometry = current.m_geometry;
    const auto size = model ? model->maxDimensions() : geometry.m_dimensions;
    if ( size == glm::vec3{} && geometry.m_collisionMesh.empty() )
      return;
    if ( m_collisionDebugRadius > 0.F && model )
    {
      const auto& transform = current.m_transform;
      const auto center = glm::conjugate( transform.m_rotation ) *
                          ( m_collisionDebugCenter - worldCenter( transform ) );
      const auto delta = center - transform.m_scale * model->maxDimensionsOffset();
      const auto half = .5F * glm::abs( transform.m_scale ) * size;
      const auto gap = glm::max( glm::abs( delta ) - half, glm::vec3{} );
      if ( glm::dot( gap, gap ) > m_collisionDebugRadius * m_collisionDebugRadius )
        return;
    }
    const auto dimensions =
        model && m_collisionDebug.m_current
            ? engine::game::currentDimensions( *model, current )
            : geometry.m_dimensions;
    m_debugSubmissions.push_back( { .m_current = current,
                                    .m_model = model,
                                    .m_dimensions = dimensions } );
  }

  auto RendererRich::pushBox( glm::vec3 color, const engine::game::RenderStates& states ) -> void
  {
    if ( modelsOnly() )
      return;
    m_boxes.push_back( { .m_color = color, .m_dimensions = states.m_current.m_geometry.m_dimensions,
                         .m_poseIndex = recordPair( states ) } );
  }

  auto RendererRich::pushParticleBatch(
      const engine::game::ParticleBatch& particleBatch ) -> void
  {
    if ( modelsOnly() )
      return;
    // Stable emission order lets us merge surviving serials in one pass.
    // The snapshots contain values only. Reused storage has a new serial.
    std::size_t old = 0;
    for ( const auto& instance : particleBatch.instances() )
    {
      while ( old < m_previousParticles.size() &&
              ( m_previousParticles[ old ].m_batch != particleBatch.id() ||
                m_previousParticles[ old ].m_instance.m_serial <
                    instance.m_serial ) )
        ++old;
      const bool found =
          old < m_previousParticles.size() &&
          m_previousParticles[ old ].m_instance.m_serial == instance.m_serial;
      m_particles.push_back(
          { .m_batch = particleBatch.id(),
            .m_instance = instance,
            .m_previous = found ? old : m_previousParticles.size() } );
    }
  }

  auto RendererRich::pushDecal( const engine::game::Decal& decal ) -> void
  {
    if ( !modelsOnly() )
      m_decals.push_back( &decal );
  }

  auto RendererRich::pushSprite( const engine::game::Sprite& sprite ) -> void
  {
    const auto index = m_screenQuads.size();
    submitQuad( sprite, sprite.color(), sprite.textureId() );
    if ( sprite.worldAnchor() && m_screenQuads.size() != index )
      m_screenQuads.back().m_worldAnchor = sprite.worldAnchor();
  }

  auto RendererRich::pushFilledArea( const engine::game::FilledArea& area )
      -> void
  {
    const auto index = m_screenQuads.size();
    submitQuad( area, area.color(), area.textureId() );
    if ( m_screenQuads.size() != index )
      m_fills.push_back( { .m_quadIndex = index,
                           .m_maskId = area.maskId(),
                           .m_surface = area.surface() } );
  }

  auto RendererRich::pushRectangle( const engine::game::Rectangle& rectangle ) -> void
  {
    submitQuad( rectangle, rectangle.color(), AssetId::None );
  }

  auto RendererRich::submitQuad( const engine::game::Rectangle& entity,
                                  glm::vec4 color, AssetId textureId ) -> void
  {
    if ( m_submittingInset )
      return;
    const auto size = entity.dimensions();
    color.a *= entity.opacity();
    if ( !entity.isVisible() || color.a <= 0 || size.x <= 0 || size.y <= 0 )
      return;

    const auto origin = entity.position();
    m_screenQuads.push_back( { .m_rect = { origin.x, origin.y, size.x, size.y },
                               .m_angle = entity.rotation(),
                               .m_color = color,
                               .m_textureId = textureId } );
  }

  auto RendererRich::drawScreenQuads( int width, int height ) -> void
  {
    GLuint active = 0;
    auto fill = m_fills.begin();
    auto line = m_texts.begin();
    glBindVertexArray( 0 );
    glDisable( GL_DEPTH_TEST );
    glEnable( GL_BLEND );
    glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );

    const auto aspect =
        static_cast< float >( width ) / static_cast< float >( height );
    for ( std::size_t i = 0; i < m_screenQuads.size(); ++i )
    {
      const auto& quad = m_screenQuads[ i ];
      auto rect = quad.m_rect;
      if ( const auto& anchor = quad.m_worldAnchor )
      {
        if ( m_cameras.empty() || m_overviewActive )
          continue;
        const auto point = glm::mix( anchor->m_previous, anchor->m_current,
                                     m_interpolationAlpha );
        const auto clip = m_viewProjection * glm::vec4{ point, 1.F };
        if ( clip.w <= 0.F || std::abs( clip.x ) > clip.w ||
             std::abs( clip.y ) > clip.w || std::abs( clip.z ) > clip.w )
          continue;
        rect.x = .5F * ( 1.F + clip.x / clip.w - rect.z );
        rect.y = .5F * ( 1.F - clip.y / clip.w - rect.w );
      }
      const bool filled = fill != m_fills.end() && fill->m_quadIndex == i;
      const auto& program = filled ? m_fill : m_quad;
      if ( active != program.m_program )
      {
        active = program.m_program;
        glUseProgram( active );
      }
      if ( filled )
      {
        glUniform1fv( m_surface,
                      static_cast< GLsizei >( fill->m_surface.size() ),
                      fill->m_surface.data() );
        glUniform1f( m_maskSlice,
                     bindTexture( fill->m_maskId, 1, false, Texels::Raw ) );
        ++fill;
      }
      const auto c = std::cos( quad.m_angle ), sine = std::sin( quad.m_angle );
      glUniform4f( program.m_rotation, c, sine * aspect, -sine / aspect, c );
      float slice = 0.F;
      if ( line != m_texts.end() && line->m_quadIndex == i )
      {
        const auto pixels = static_cast< int >( std::clamp(
            std::round( rect.w * static_cast< float >( height ) ), 1.F,
            static_cast< float >( m_maxTextureSize ) ) );
        if ( !line->m_texture )
          glGenTextures( 1, &line->m_texture );
        glActiveTexture( GL_TEXTURE0 );
        glBindTexture( GL_TEXTURE_2D_ARRAY, line->m_texture );
        glBindSampler( 0, m_clampSampler );
        m_textureBindings.front() = {};
        if ( pixels != line->m_height )
        {
          glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 0 );
          line->m_width = webUploadTextLine( line->m_content.c_str(), pixels,
                                             m_maxTextureSize );
          line->m_height = pixels;
        }
        const float natural = static_cast< float >( line->m_width ) / static_cast< float >( width );
        rect.z = rect.z > 0.F ? std::min( natural, rect.z ) : natural;
        ++line;
      }
      else
        slice = bindTexture( quad.m_textureId, 0, false, Texels::Raw );
      glUniform4fv( program.m_rect, 1, glm::value_ptr( rect ) );
      glUniform4fv( program.m_color, 1, glm::value_ptr( quad.m_color ) );
      glUniform1f( program.m_slice, slice );
      glDrawArrays( GL_TRIANGLE_STRIP, 0, 4 );
    }
    glDisable( GL_BLEND );
  }

  auto RendererRich::pushText( const engine::game::Text& text ) -> void
  {
    const float height = text.height() > 0.F ? text.height() : text.dimensions().y;
    auto color = text.color();
    color.a *= text.opacity();
    if ( m_submittingInset || !text.isVisible() || color.a <= 0.F ||
         text.text().empty() || !( height > 0.F ) )
      return;
    if ( m_textCount == m_texts.size() )
      m_texts.emplace_back();
    auto& line = m_texts[ m_textCount++ ];
    if ( line.m_content != text.text() )
    {
      line.m_content = text.text();
      line.m_height = 0;
    }
    line.m_quadIndex = m_screenQuads.size();
    m_screenQuads.push_back( { .m_rect = { text.position(), text.dimensions().x, height },
                               .m_angle = text.rotation(), .m_color = color,
                               .m_textureId = AssetId::None } );
  }

  auto RendererRich::prepareMetrics( int width, int height ) -> void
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

    const auto label = "FPS " + std::to_string( std::lround( m_performanceMetrics.m_fps ) ) +
                       "\nTPS " + std::to_string( std::lround( m_performanceMetrics.m_tps ) ) +
                       "\nTICK " + milliseconds( m_performanceMetrics.m_tickMs ) + " MS" +
                       "\nRENDER " + milliseconds( m_performanceMetrics.m_renderMs ) + " MS";
    std::vector< engine::game::Vertex > vertices;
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
          vertices.push_back( engine::game::Vertex{ .m_position = point } );
      }

      x += 4.0F * pixel;
    }

    glBindBuffer( GL_ARRAY_BUFFER, m_screenBuffer );
    glBufferData( GL_ARRAY_BUFFER,
                  static_cast< GLsizeiptr >( vertices.size() *
                                             sizeof( engine::game::Vertex ) ),
                  vertices.data(), GL_DYNAMIC_DRAW );
    m_metricsVertexCount = static_cast< GLsizei >( vertices.size() );
    m_metricsWidth = width;
    m_metricsHeight = height;
  }

  auto RendererRich::drawMetrics( int width, int height ) -> void
  {
    // The label changes once per sample. Its clip coordinates also depend on
    // the viewport.
    if ( m_metricsVertexCount == 0 || width != m_metricsWidth ||
         height != m_metricsHeight )
      prepareMetrics( width, height );

    glDisable( GL_DEPTH_TEST );
    glDisable( GL_BLEND );

    glUniform1i( uniform( "uScreen" ), GL_TRUE );
    const glm::mat4 identity{ 1.0F };
    glUniformMatrix4fv( uniform( "uMatrix[0]" ), 1, GL_FALSE, glm::value_ptr( identity ) );
    glUniformMatrix4fv( uniform( "uModel[0]" ), 1, GL_FALSE,
                        glm::value_ptr( identity ) );
    bindPlainMaterial();

    glBindVertexArray( m_screenVao );
    glDrawArrays( GL_TRIANGLES, 0, m_metricsVertexCount );
  }

  auto RendererRich::prepareShadowMaps( std::size_t count ) -> void
  {
    if ( count < m_shadowFramebuffers.size() )
      return;

    GLint maxLayers{};
    glGetIntegerv( GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers );

    if ( maxLayers < 0 || std::cmp_greater( count, maxLayers ) )
      throw std::runtime_error( "Rich renderer: shadow map array exceeds hardware limit" );
    if ( std::cmp_equal( m_shadowFramebuffers.size(), maxLayers ) )
      return;

    // Live shadow maps, then one camera-depth slice when supported.
    // Reserve a bounded number of high layers for cached rigid depth.
    const auto capacity =
        count == 0 ? 1U : std::bit_ceil( std::max( count, std::size_t{ 4 } ) );
    const auto extra = std::min( count, m_fixedDepthReady.size() ) + 1U;
    count = std::min( std::max( capacity, count + extra ),
                      static_cast< std::size_t >( maxLayers ) );
    m_fixedDepthReady.fill( false );
    glDeleteFramebuffers( static_cast< GLsizei >( m_shadowFramebuffers.size() ),
                          m_shadowFramebuffers.data() );
    m_shadowFramebuffers.clear();
    glDeleteTextures( 1, &m_shadowTexture );
    m_shadowTexture = 0;

    glGenTextures( 1, &m_shadowTexture );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_shadowTexture );
    glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_DEPTH_COMPONENT24,
                    shadowSize, shadowSize, static_cast< GLsizei >( count ) );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
    glTexParameteri( GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
    glBindTexture( GL_TEXTURE_2D_ARRAY, 0 );

    // Each framebuffer keeps its depth layer until the array is replaced.
    // Validate it here to avoid a synchronous WebGL query on every pass.
    m_shadowFramebuffers.resize( count );
    glGenFramebuffers( static_cast< GLsizei >( count ),
                       m_shadowFramebuffers.data() );
    for ( std::size_t i = 0; i < count; ++i )
    {
      glBindFramebuffer( GL_FRAMEBUFFER, m_shadowFramebuffers[ i ] );
      constexpr GLenum none = GL_NONE;
      glDrawBuffers( 1, &none );
      glReadBuffer( GL_NONE );
      glFramebufferTextureLayer( GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                                 m_shadowTexture, 0,
                                 static_cast< GLint >( i ) );
      if ( glCheckFramebufferStatus( GL_FRAMEBUFFER ) !=
           GL_FRAMEBUFFER_COMPLETE )
        throw std::runtime_error(
            "Rich renderer: incomplete shadow framebuffer" );
    }
    glBindFramebuffer( GL_FRAMEBUFFER, 0 );
    m_shadowDirty = true;
  }

  auto RendererRich::intersectsClip( glm::vec3 lower, glm::vec3 upper,
                                     const glm::mat4& mvp ) -> bool
  {
    // With constant w, each clip coordinate is affine. Take its minimum
    // and maximum directly, keeping the same addition order as mvp * p.
    if ( mvp[ 0 ].w == 0.F && mvp[ 1 ].w == 0.F && mvp[ 2 ].w == 0.F )
    {
      const auto w = mvp[ 3 ].w;
      for ( int i = 0; i < 3; ++i )
      {
        const auto x = mvp[ 0 ][ i ], y = mvp[ 1 ][ i ], z = mvp[ 2 ][ i ];
        const auto t = mvp[ 3 ][ i ];
        const auto low = ( x * ( x < 0.F ? upper.x : lower.x ) +
                           y * ( y < 0.F ? upper.y : lower.y ) ) +
                         ( z * ( z < 0.F ? upper.z : lower.z ) + t );
        const auto high = ( x * ( x < 0.F ? lower.x : upper.x ) +
                            y * ( y < 0.F ? lower.y : upper.y ) ) +
                          ( z * ( z < 0.F ? lower.z : upper.z ) + t );
        if ( low > w || high < -w )
          return false;
      }
      return true;
    }

    // Conservative homogeneous clip test of the mesh's eight AABB corners.
    // Reject only if every corner lies outside the same clip plane.
    unsigned common = 63U;

    for ( unsigned corner = 0; corner < 8U; ++corner )
    {
      const glm::vec4 p =
          mvp * glm::vec4{ ( corner & 1U ) != 0U ? upper.x : lower.x,
                           ( corner & 2U ) != 0U ? upper.y : lower.y,
                           ( corner & 4U ) != 0U ? upper.z : lower.z, 1.0F };
      unsigned outside = 0U;
      if ( p.x < -p.w ) outside |= 1U;
      if ( p.x > p.w ) outside |= 2U;
      if ( p.y < -p.w ) outside |= 4U;
      if ( p.y > p.w ) outside |= 8U;
      if ( p.z < -p.w ) outside |= 16U;
      if ( p.z > p.w ) outside |= 32U;
      common &= outside;

      if ( common == 0U )
        return true;
    }

    return false;
  }

  auto RendererRich::materialInfo( AssetId materialId ) const -> MaterialInfo
  {
    if ( materialId == AssetId::None )
      return {};
    const auto& data = m_assetReader->materialData( materialId );
    return { .m_materialId = materialId,
             .m_alphaMode = data.m_alphaMode,
             .m_layerCount = data.m_layers.size() };
  }

  auto RendererRich::prepareSkinning( std::span< const ModelSubmission > models ) -> void
  {
    m_skinMatrices.resize( m_insetCached ? m_insetBoneStart : m_skinCount );
    m_uploadedBoneOffset = m_skinMatrices.size();
    if ( m_skinMatrices.empty() )
      return;

    for ( const auto& model : models )
    {
      const auto& pose = m_currentPoses[ model.m_poseIndex ];
      if ( pose.m_boneCount == 0 )
        continue;

      const auto previous = model.m_previousBones;
      const auto current = model.m_currentBones;
      const auto& asset = m_assetReader->model( model.m_modelId );
      const auto& bones = asset.data().m_bones;
      const auto offset = pose.m_boneOffset;
      for ( const auto i : asset.boneOrder() )
      {
        // Starting or stopping a clip interpolates from or to the bind pose.
        const auto joint = [ & ]( std::span< const engine::game::BonePose > poses )
            -> engine::game::BonePose
        {
          if ( !poses.empty() )
            return poses[ i ];
          const auto& bone = bones[ i ];
          return { .m_translation = glm::make_vec3( bone.m_translation.data() ),
                   .m_rotation = glm::make_quat( bone.m_rotation.data() ),
                   .m_scale = glm::make_vec3( bone.m_scale.data() ) };
        };
        const auto local = engine::game::interpolate( joint( previous ), joint( current ),
                                                       m_interpolationAlpha );

        auto matrix = glm::scale( glm::mat4_cast( local.m_rotation ), local.m_scale );
        matrix[ 3 ] = glm::vec4{ local.m_translation, 1.0F };
        if ( bones[ i ].m_parentIndex >= 0 )
          matrix = m_skinMatrices[ offset + static_cast< std::size_t >(
                                                bones[ i ].m_parentIndex ) ] *
                   matrix;
        m_skinMatrices[ offset + i ] = matrix;
      }

      // Children need the parent's global transform before inverse bind is applied.
      for ( std::size_t i = 0; i < bones.size(); ++i )
        m_skinMatrices[ offset + i ] *= glm::make_mat4( bones[ i ].m_inverseBind.data() );
    }
  }

  auto RendererRich::bindSkin( const Pose& pose ) -> void
  {
    // Share one upload across the shadow, camera and inset passes.
    // On smaller blocks try one view at a time, then a single rig.
    std::size_t offset = 0;
    auto count = m_skinMatrices.size();
    if ( count > m_boneCapacity && m_insetCamera )
    {
      if ( pose.m_boneOffset < m_insetBoneStart )
        count = m_insetBoneStart;
      else
      {
        offset = m_insetBoneStart;
        count -= offset;
      }
    }
    if ( count > m_boneCapacity )
    {
      offset = pose.m_boneOffset;
      count = pose.m_boneCount;
    }
    if ( m_uploadedBoneOffset != offset )
    {
      glBufferSubData( GL_UNIFORM_BUFFER, 0,
                       static_cast< GLsizeiptr >( count * sizeof( glm::mat4 ) ),
                       &m_skinMatrices[ offset ] );
      m_uploadedBoneOffset = offset;
    }
    const auto first = pose.m_boneOffset - offset;
    glUniform1i( uniform( "uSkin" ), static_cast< GLint >( first + 1 ) );
  }

  auto RendererRich::drawBlendedPart( const BlendedPart& draw ) -> void
  {
    const auto& pose = m_currentPoses[ draw.m_poseIndex ];
    if ( pose.m_boneCount != 0 )
    {
      bindSkin( pose );
      glUniform1i( uniform( "uPartBone" ), draw.m_part->m_boneIndex );
    }
    bindMaterial( m_assetReader->materialData( draw.m_material ), false );
    glUniform1f( uniform( "uOpacity" ),
                 presentationOpacity( draw.m_poseIndex ) );
    drawMesh( draw.m_part->m_meshBuffers, draw.m_model,
              m_viewProjection * draw.m_model );
    if ( pose.m_boneCount != 0 )
      glUniform1i( uniform( "uSkin" ), 0 );
  }

  auto RendererRich::collectShadowCasters( std::span< const ModelSubmission > scene,
                                           std::span< const PresentedModel > presented )
      -> bool
  {
    // Movement and fading can start or stop on any tick. Compare the
    // actual geometry instead of retaining entity or asset pointers.
    m_fixedIndices.clear();
    m_movingIndices.clear();
    m_nextCasters.clear();
    for ( std::size_t i = 0; i < scene.size(); ++i )
    {
      const auto& model = scene[ i ];
      if ( !model.m_castsShadow || presented[ i ].m_opacity <= 0.0F )
        continue;
      if ( m_currentPoses[ model.m_poseIndex ].m_boneCount != 0 ||
           presented[ i ].m_opacity != 1.0F || poseVariesWithinTick( model.m_poseIndex ) )
      {
        m_movingIndices.push_back( i );
        continue;
      }
      m_fixedIndices.push_back( i );
      m_nextCasters.push_back( { .m_model = model.m_modelId,
                                 .m_material = model.m_materialOverride.m_materialId,
                                 .m_matrix = presented[ i ].m_matrix } );
    }
    const bool stable = !m_fixedIndices.empty() && !m_movingIndices.empty() &&
                        m_shadowMatrices.size() == m_cachedShadowMatrices.size() &&
                        m_fixedCasters == m_nextCasters;
    m_fixedCasters.swap( m_nextCasters );
    return stable;
  }

  auto RendererRich::drawShadowMaps( std::span< const ModelSubmission > scene,
                                     std::span< const PresentedModel > presented ) -> void
  {
    const bool stable = collectShadowCasters( scene, presented );
    if ( !stable )
      m_fixedDepthReady.fill( false );

    glViewport( 0, 0, shadowSize, shadowSize );
    glDepthMask( GL_TRUE );
    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.0F, 1.0F );
    // Keep one free layer between live shadows and the static depth cache.
    const auto spare = m_shadowFramebuffers.size() - m_shadowMatrices.size();
    const auto slots =
        std::min( m_fixedDepthReady.size(), spare ? spare - 1U : 0U );
    for ( std::size_t i = 0; i < m_shadowMatrices.size(); ++i )
    {
      const auto target = m_shadowFramebuffers[ i ];
      m_viewProjection = m_shadowMatrices[ i ];
      // Changing projections and geometry use the regular single pass.
      if ( !stable || i >= slots || m_viewProjection != m_cachedShadowMatrices[ i ] )
      {
        if ( i < slots )
          m_fixedDepthReady[ i ] = false;
        glBindFramebuffer( GL_FRAMEBUFFER, target );
        glClear( GL_DEPTH_BUFFER_BIT );
        drawModels( scene, presented, ModelPass::Shadow );
        continue;
      }

      const auto source = m_shadowFramebuffers[ m_shadowFramebuffers.size() - 1 - i ];
      if ( !m_fixedDepthReady[ i ] )
      {
        glBindFramebuffer( GL_FRAMEBUFFER, source );
        glClear( GL_DEPTH_BUFFER_BIT );
        drawModels( scene, presented, ModelPass::FixedShadow );
        m_fixedDepthReady[ i ] = true;
      }
      glBindFramebuffer( GL_READ_FRAMEBUFFER, source );
      glBindFramebuffer( GL_DRAW_FRAMEBUFFER, target );
      glBlitFramebuffer( 0, 0, shadowSize, shadowSize, 0, 0, shadowSize, shadowSize,
                         GL_DEPTH_BUFFER_BIT, GL_NEAREST );
      drawModels( scene, presented, ModelPass::MovingShadow );
    }
    glDisable( GL_POLYGON_OFFSET_FILL );
    m_shadowDirty = false;
  }

  auto RendererRich::drawModels( std::span< const ModelSubmission > models,
                                 std::span< const PresentedModel > presented,
                                 ModelPass pass, const glm::vec3* hazeOrigin,
                                 float minCoverage )
      -> void
  {
    const bool depthPass = pass != ModelPass::Color;
    const bool prepass = pass == ModelPass::CameraDepth;
    auto& draws = m_instanceDraws;
    draws.clear();
    draws.reserve( models.size() );

    // Only immutable model materials are shared. Box colors change per draw.
    auto previousMaterialId = AssetId::None;
    bool opaqueDepth = false;
    float boundOpacity = 1.0F;
    std::span< const std::size_t > indices;
    if ( pass == ModelPass::FixedShadow )
      indices = m_fixedIndices;
    else if ( pass == ModelPass::MovingShadow )
      indices = m_movingIndices;
    const bool subset = pass == ModelPass::FixedShadow || pass == ModelPass::MovingShadow;
    const auto count = subset ? indices.size() : models.size();
    for ( std::size_t item = 0; item < count; ++item )
    {
      const auto i = subset ? indices[ item ] : item;
      const auto opacity = presented[ i ].m_opacity;
      if ( opacity <= 0.0F )
        continue;
      const auto& model = models[ i ];
      if ( pass == ModelPass::Shadow && !model.m_castsShadow )
        continue;
      if ( pass == ModelPass::ContactDepth && opacity != 1.F )
        continue;

      if ( prepass && ( opacity != 1.0F ||
                        m_currentPoses[ model.m_poseIndex ].m_boneCount != 0 ) )
        continue;

      // Only omit geometry entirely hidden by mist. Keep off-screen casters.
      if ( hazeOrigin )
      {
        const auto center = presented[ i ].m_maxDimensionsCenter;
        if ( glm::distance( center, *hazeOrigin ) >
             hazeDistance + 0.5F * glm::length( glm::mat3{ presented[ i ].m_matrix } * model.m_maxDimensions ) )
          continue;
      }

      const auto& matrix = presented[ i ].m_matrix;
      const auto mvp = m_viewProjection * matrix;
      const auto& pose = m_currentPoses[ models[ i ].m_poseIndex ];
      const bool animated = pose.m_boneCount != 0;
      auto& modelBuffers = *presented[ i ].m_buffers;
      if ( animated )
      {
        // Only the whole model bounds include all poses, including blends.
        const auto half = model.m_maxDimensions * 0.5F;
        const auto center = modelBuffers.m_center + model.m_maxDimensionsOffset;
        if ( !intersectsClip( center - half, center + half, mvp ) )
          continue;
      }
      if ( !depthPass && animated && !draws.empty() )
      {
        if ( boundOpacity != 1.0F )
        {
          glUniform1f( uniform( "uOpacity" ), 1.0F );
          boundOpacity = 1.0F;
        }
        drawBatches( draws, false );
        draws.clear();
        previousMaterialId = AssetId::None;
      }
      if ( animated )
        bindSkin( pose );

      auto& parts = modelBuffers.m_parts;
      for ( std::size_t j = 0; j < parts.size(); ++j )
      {
        auto& part = parts[ j ];
        const auto material = model.m_materialOverride.m_materialId == AssetId::None
                                  ? part.m_material
                                  : model.m_materialOverride;
        // Only fully covered parts can occlude without reading a material.
        if ( prepass && material.m_alphaMode != engine::game::AlphaMode::Opaque )
          continue;
        if ( depthPass &&
             material.m_alphaMode == engine::game::AlphaMode::Blend )
          continue;

        // Bind-pose bounds can exclude animated limbs.
        auto& buffers = part.m_meshBuffers;
        if ( buffers.m_vao == 0 )
          buffers = uploadMesh(
              m_assetReader->model( model.m_modelId ).data().m_parts.at( j ).mesh() );
        if ( animated )
          glUniform1i( uniform( "uPartBone" ), part.m_boneIndex );
        else if ( !intersectsClip( buffers.m_lower, buffers.m_upper, mvp ) )
          continue;
        if ( prepass )
        {
          // Estimate pixel coverage from the transformed box at its center.
          // Skipping a small occluder never skips its regular color draw.
          const auto half = ( buffers.m_upper - buffers.m_lower ) * 0.5F;
          const auto center = mvp * glm::vec4{ buffers.m_lower + half, 1.0F };
          const auto extent = glm::abs( mvp[ 0 ] ) * half.x +
                              glm::abs( mvp[ 1 ] ) * half.y +
                              glm::abs( mvp[ 2 ] ) * half.z;
          if ( extent.x * extent.y < minCoverage * center.w * center.w )
            continue;
        }
        // Blend after opaque geometry and sky. Queue individual parts,
        // since a model may contain both opaque and translucent materials.
        if ( material.m_alphaMode == engine::game::AlphaMode::Blend )
        {
          m_blended.push_back( { .m_part = &part,
                                 .m_material = material.m_materialId,
                                 .m_poseIndex = model.m_poseIndex,
                                 .m_model = matrix } );
          continue;
        }
        const bool depthOnly =
            depthPass && material.m_alphaMode == engine::game::AlphaMode::Opaque;
        // Group rigid depth writers only at identical opacity. Keep
        // skinning per model and translucent parts in depth order.
        if ( !animated && ( !depthPass || opacity == 1.0F ) )
        {
          const InstanceDraw draw{
              .m_meshBuffers = &buffers,
              .m_materialId = depthOnly ? AssetId::None : material.m_materialId,
              .m_model = &matrix,
              .m_mvp = mvp,
              .m_opacity = opacity };
          if ( depthPass )
            draws.push_back( draw );
          else
            queueCameraInstance( draws, draw );
          continue;
        }
        if ( material.m_materialId != previousMaterialId && !( depthOnly && opaqueDepth ) )
          bindMaterial( m_assetReader->materialData( material.m_materialId ), depthPass );
        if ( opacity != boundOpacity )
        {
          glUniform1f( uniform( "uOpacity" ), opacity );
          boundOpacity = opacity;
        }
        previousMaterialId = material.m_materialId;
        opaqueDepth = depthOnly;
        drawMesh( buffers, matrix, mvp );
      }
      if ( animated )
        glUniform1i( uniform( "uSkin" ), 0 );
    }

    if ( boundOpacity != 1.0F )
      glUniform1f( uniform( "uOpacity" ), 1.0F );
    if ( !draws.empty() )
      drawBatches( draws, depthPass );
  }

  auto RendererRich::queueCameraInstance( std::vector< InstanceDraw >& draws,
                                          InstanceDraw draw ) -> void
  {
    const auto& buffers = *draw.m_meshBuffers;
    const auto& matrix = *draw.m_model;
    auto insertion = draws.end();
    const auto half = ( buffers.m_upper - buffers.m_lower ) * 0.5F;
    const auto center =
        glm::vec3{ matrix * glm::vec4{ buffers.m_lower + half, 1.0F } };
    const auto axes = glm::mat3{ matrix };
    const auto extent = glm::abs( axes[ 0 ] ) * half.x +
                        glm::abs( axes[ 1 ] ) * half.y +
                        glm::abs( axes[ 2 ] ) * half.z;
    draw.m_lower = center - extent;
    draw.m_upper = center + extent;
    // Keep the first writer at equal depth. Move instances only past
    // disjoint bounds, with bounded lookback even in large scenes.
    const auto limit = std::min( draws.size(), modelInstanceCapacity );
    for ( std::size_t k = 1; k <= limit; ++k )
    {
      const auto& prior = draws[ draws.size() - k ];
      if ( ( prior.m_opacity == 1.0F ) != ( draw.m_opacity == 1.0F ) )
        break;
      if ( prior.m_opacity == draw.m_opacity && prior.m_meshBuffers == &buffers &&
           prior.m_materialId == draw.m_materialId )
      {
        insertion -= static_cast< std::ptrdiff_t >( k - 1 );
        break;
      }
      if ( prior.m_lower.x <= draw.m_upper.x &&
           prior.m_upper.x >= draw.m_lower.x &&
           prior.m_lower.z <= draw.m_upper.z &&
           prior.m_upper.z >= draw.m_lower.z &&
           prior.m_lower.y <= draw.m_upper.y &&
           prior.m_upper.y >= draw.m_lower.y )
        break;
    }
    draws.insert( insertion, draw );
  }

  auto RendererRich::drawBatches( std::vector< InstanceDraw >& draws,
                                  bool depthPass ) -> void
  {
    if ( depthPass )
      std::ranges::sort(
          draws,
          []( const InstanceDraw& a, const InstanceDraw& b ) -> bool
          {
            if ( a.m_materialId != b.m_materialId )
              return a.m_materialId < b.m_materialId;
            return a.m_meshBuffers->m_vao < b.m_meshBuffers->m_vao;
          } );

    std::array< glm::mat4, modelInstanceCapacity > transforms;
    std::array< glm::mat4, modelInstanceCapacity > models;
    const auto location = uniform( "uMatrix[0]" );
    const auto modelLocation = uniform( "uModel[0]" );
    float batchOpacity = 1.0F;
    for ( std::size_t first = 0; first < draws.size(); )
    {
      const auto& draw = draws[ first ];
      if ( batchOpacity != draw.m_opacity )
      {
        batchOpacity = draw.m_opacity;
        glUniform1f( uniform( "uOpacity" ), batchOpacity );
      }
      if ( first == 0 || draw.m_materialId != draws[ first - 1 ].m_materialId )
      {
        if ( draw.m_materialId != AssetId::None )
          bindMaterial( m_assetReader->materialData( draw.m_materialId ),
                        depthPass );
        else
          bindPlainMaterial();
      }

      std::size_t count = 0;
      while ( count < modelInstanceCapacity && first + count < draws.size() )
      {
        const auto& next = draws[ first + count ];
        if ( next.m_opacity != draw.m_opacity || next.m_meshBuffers != draw.m_meshBuffers ||
             next.m_materialId != draw.m_materialId )
          break;

        if ( !depthPass )
          models[ count ] = *next.m_model;
        transforms[ count++ ] = next.m_mvp;
      }
      const auto instances = static_cast< GLsizei >( count );
      glUniformMatrix4fv( location, instances, GL_FALSE, glm::value_ptr( transforms.front() ) );
      if ( !depthPass )
        glUniformMatrix4fv( modelLocation, instances, GL_FALSE,
                            glm::value_ptr( models.front() ) );
      glBindVertexArray( draw.m_meshBuffers->m_vao );
      glDrawElementsInstanced( GL_TRIANGLES, draw.m_meshBuffers->m_indexCount,
                               draw.m_meshBuffers->m_indexType, nullptr, instances );
      first += count;
    }
    if ( batchOpacity != 1.0F )
      glUniform1f( uniform( "uOpacity" ), 1.0F );
  }

  auto RendererRich::prepareEffects() -> void
  {
    // Five vec4s per instance, below WebGL2's minimum uniform budget.
    const std::string vertex = "#version 300 es\n#define CAPACITY " +
                               std::to_string( effectInstanceCapacity ) +
                               R"glsl(
uniform mat4 uViewProjection;
uniform vec4 uData[5 * CAPACITY];
out vec3 uv;
out vec4 tint;
out float coverage;
void main()
{
  int i = 5 * gl_InstanceID;
  vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  vec3 center = uData[i].xyz;
  vec3 world = center + uData[i+1].xyz * (p.x-0.5) + uData[i+2].xyz * (0.5-p.y);
  gl_Position = uViewProjection * vec4(world, 1.0);
  uv = vec3(mix(uData[i+3].xy, uData[i+3].zw, p), uData[i].w);
  tint = uData[i+4];
  coverage = uData[i+1].w;
}
)glsl";
    const auto fragment =
        std::string{ "#version 300 es\nprecision highp float;\n" } +
        colorSpace + R"glsl(
uniform highp sampler2DArray uTexture;
in vec3 uv;
in vec4 tint;
in float coverage;
out vec4 result;
void main()
{
  // Use the same screen coverage as a fading supporting surface.
  if (coverage < 1.0 && fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy),
       vec2(0.06711056, 0.00583715)))) >= coverage) discard;
  result = texture(uTexture, uv) * vec4(linearColor(max(tint.rgb, vec3(0.0))) * exposureScale, tint.a);
}
)glsl";
    m_effectProgram = linkProgram( vertex.c_str(), fragment.c_str() );
    m_effectProjection =
        glGetUniformLocation( m_effectProgram, "uViewProjection" );
    m_effectData = glGetUniformLocation( m_effectProgram, "uData[0]" );
  }

  auto RendererRich::drawEffects( const glm::mat4& view, glm::vec3 eye,
                                  bool perspective, bool inset ) -> void
  {
    if ( m_blended.empty() &&
         ( inset || ( m_decals.empty() && m_particles.empty() ) ) )
      return;

    const auto axes = glm::transpose( glm::mat3{ view } );
    for ( auto& draw : m_blended )
    {
      const auto& mesh = draw.m_part->m_meshBuffers;
      const auto center =
          draw.m_model *
          glm::vec4{ ( mesh.m_lower + mesh.m_upper ) * .5F, 1.F };
      draw.m_depth = glm::dot( axes[ 2 ], glm::vec3{ center } - eye );
    }
    std::ranges::sort( m_blended, {}, &BlendedPart::m_depth );
    const auto append = [ & ]( AssetId texture, glm::vec3 center,
                               glm::vec3 width, glm::vec3 height, glm::vec4 uv,
                               glm::vec4 color, float coverage ) -> void
    {
      if ( perspective )
        color.a *= 1.F - glm::smoothstep( hazeDistance * .28F, hazeDistance,
                                          glm::distance( eye, center ) );
      if ( color.a <= 0.F || coverage <= 0.F )
        return;
      const auto clip = m_viewProjection * glm::vec4{ center, 1.F };
      const auto radius =
          .5F * ( glm::abs( m_viewProjection * glm::vec4{ width, 0.F } ) +
                  glm::abs( m_viewProjection * glm::vec4{ height, 0.F } ) );
      if ( std::abs( clip.x ) > clip.w + radius.w + radius.x ||
           std::abs( clip.y ) > clip.w + radius.w + radius.y ||
           std::abs( clip.z ) > clip.w + radius.w + radius.z )
        return;
      if ( texture != AssetId::None && !m_colorSlices.contains( texture ) )
        bindTexture( texture, 0, false, Texels::Color );
      const auto slice =
          texture == AssetId::None
              ? TextureSlice{ .m_page = m_whiteTexture, .m_layerIndex = 0.F }
              : m_colorSlices.at( texture );
      m_effects.push_back(
          { .m_texture = texture,
            .m_page = slice.m_page,
            .m_depth = glm::dot( axes[ 2 ], center - eye ),
            .m_data = { glm::vec4{ center, slice.m_layerIndex },
                        glm::vec4{ width, coverage }, glm::vec4{ height, 0.F },
                        uv, color } } );
    };

    glUseProgram( m_effectProgram );
    glUniformMatrix4fv( m_effectProjection, 1, GL_FALSE,
                        glm::value_ptr( m_viewProjection ) );
    glBindVertexArray( 0 );
    glEnable( GL_BLEND );
    glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
    glDepthMask( GL_FALSE );
    const auto flush = [ & ]( std::span< const EffectQuad > effects ) -> void
    {
      std::array< glm::vec4, 5 * effectInstanceCapacity > data;
      for ( std::size_t i = 0; i < effects.size(); )
      {
        const auto& first = effects[ i ];
        bindTexture( first.m_texture, 0, false, Texels::Color );
        std::size_t count = 0;
        while ( i < effects.size() && count < effectInstanceCapacity &&
                effects[ i ].m_page == first.m_page )
        {
          std::ranges::copy( effects[ i ].m_data, data.data() + count * 5 );
          ++count;
          ++i;
        }
        glUniform4fv( m_effectData, static_cast< GLsizei >( count * 5 ),
                      glm::value_ptr( data.front() ) );
        glDrawArraysInstanced( GL_TRIANGLE_STRIP, 0, 4,
                               static_cast< GLsizei >( count ) );
      }
    };

    if ( !inset )
    {
      // Preserve insertion order on the same surface. Crop the original UVs
      // along with the quad so the visible part never stretches after a cut.
      glEnable( GL_POLYGON_OFFSET_FILL );
      // A slope bias pulls marks through nearby geometry as the camera tilts.
      // Offset only by depth units to separate coplanar fragments.
      glPolygonOffset( 0.F, -4.F );
      for ( const auto* decal : m_decals )
      {
        const auto& from = decal->previous();
        const auto& to = decal->current();
        const auto center =
            from.m_position == to.m_position
                ? to.m_position
                : glm::mix( from.m_position, to.m_position, m_interpolationAlpha );
        const auto frame = glm::mat3_cast(
            from.m_rotation == to.m_rotation
                ? to.m_rotation
                : glm::slerp( from.m_rotation, to.m_rotation, m_interpolationAlpha ) );
        if ( glm::dot( frame[ 2 ], perspective ? eye - center : axes[ 2 ] ) <= 0.F )
          continue;
        const auto size = decal->dimensions();
        for ( const auto& rect : decal->clips() )
        {
          const glm::vec2 lo{ rect }, hi{ rect.z, rect.w };
          const auto offset = ( lo + hi ) * .5F;
          const glm::vec4 uv{ .5F + lo.x / size.x, .5F - hi.y / size.y,
                              .5F + hi.x / size.x, .5F - lo.y / size.y };
          append( decal->textureId(),
                  center + frame[ 0 ] * offset.x + frame[ 1 ] * offset.y,
                  frame[ 0 ] * ( hi.x - lo.x ), frame[ 1 ] * ( hi.y - lo.y ),
                  uv, decal->color(), 1.F );
        }
      }
      flush( m_effects );
      m_effects.clear();
      glDisable( GL_POLYGON_OFFSET_FILL );

      for ( const auto& particle : m_particles )
      {
        const auto& p = particle.m_instance;
        const auto& old =
            particle.m_previous < m_previousParticles.size()
                ? m_previousParticles[ particle.m_previous ].m_instance
                : p;
        const float t = m_interpolationAlpha;
        const auto size = glm::mix( old.m_size, p.m_size, t );
        const float angle = glm::mix( old.m_angle, p.m_angle, t );
        const float c = std::cos( angle ), s = std::sin( angle );
        append( p.m_textureId, glm::mix( old.m_position, p.m_position, t ),
                ( axes[ 0 ] * c + axes[ 1 ] * s ) * size.x,
                ( axes[ 1 ] * c - axes[ 0 ] * s ) * size.y, { 0, 0, 1, 1 },
                glm::mix( old.m_color, p.m_color, t ), 1.F );
      }
      std::ranges::sort( m_effects, {}, &EffectQuad::m_depth );
    }

    // Merge sorted parts and particle batches without depth writes.
    std::span< const EffectQuad > remaining{ m_effects };
    for ( const auto& draw : m_blended )
    {
      const auto split = std::ranges::lower_bound( remaining, draw.m_depth, {},
                                                   &EffectQuad::m_depth );
      if ( split != remaining.begin() )
      {
        glUseProgram( m_effectProgram );
        glBindVertexArray( 0 );
        flush( { remaining.begin(), split } );
        remaining = { split, remaining.end() };
      }
      glUseProgram( m_program );
      drawBlendedPart( draw );
    }
    if ( !m_blended.empty() )
    {
      glUniform1f( uniform( "uOpacity" ), 1.F );
      m_blended.clear();
      glUseProgram( m_effectProgram );
      glBindVertexArray( 0 );
    }
    flush( remaining );
    m_effects.clear();
    glDepthMask( GL_TRUE );
    glDisable( GL_BLEND );
    glUseProgram( m_program );
  }

  auto RendererRich::releaseWorld() noexcept -> void
  {
    glDeleteFramebuffers( 1, &m_world.framebuffer );
    glDeleteFramebuffers( 1, &m_world.resolve );
    glDeleteRenderbuffers( 1, &m_world.color );
    glDeleteRenderbuffers( 1, &m_world.depth );
    glDeleteTextures( 1, &m_world.texture );
    m_world = {};
  }

  auto RendererRich::resizeWorld( int width, int height ) -> void
  {
    if ( m_world.width == width && m_world.height == height )
      return;
    releaseWorld();
    const auto check = []() -> void
    {
      if ( glCheckFramebufferStatus( GL_FRAMEBUFFER ) !=
           GL_FRAMEBUFFER_COMPLETE )
        throw std::runtime_error(
            "Rich renderer: incomplete world framebuffer" );
    };
    const auto attach = [ & ]( GLuint& buffer, GLenum format,
                               GLenum attachment ) -> void
    {
      glGenRenderbuffers( 1, &buffer );
      glBindRenderbuffer( GL_RENDERBUFFER, buffer );
      glRenderbufferStorageMultisample( GL_RENDERBUFFER, m_samples, format,
                                        width, height );
      glFramebufferRenderbuffer( GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER,
                                 buffer );
    };

    glGenTextures( 1, &m_world.texture );
    glActiveTexture( GL_TEXTURE0 );
    glBindTexture( GL_TEXTURE_2D, m_world.texture );
    glTexStorage2D( GL_TEXTURE_2D, 1, m_worldFormat, width, height );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
    glGenFramebuffers( 1, &m_world.framebuffer );
    glBindFramebuffer( GL_FRAMEBUFFER, m_world.framebuffer );
    attach( m_world.depth, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT );
    if ( m_samples )
    {
      attach( m_world.color, m_worldFormat, GL_COLOR_ATTACHMENT0 );
      check();
      glGenFramebuffers( 1, &m_world.resolve );
      glBindFramebuffer( GL_FRAMEBUFFER, m_world.resolve );
    }
    glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                            m_world.texture, 0 );
    check();
    m_world.width = width;
    m_world.height = height;
  }

  auto RendererRich::displayWorld() -> void
  {
    if ( m_samples )
    {
      glBindFramebuffer( GL_DRAW_FRAMEBUFFER, m_world.resolve );
      glBlitFramebuffer( 0, 0, m_world.width, m_world.height, 0, 0,
                         m_world.width, m_world.height, GL_COLOR_BUFFER_BIT,
                         GL_NEAREST );
    }

    glBindFramebuffer( GL_FRAMEBUFFER, 0 );
    glDisable( GL_DEPTH_TEST );
    glUseProgram( m_displayProgram );
    glBindVertexArray( 0 );
    glActiveTexture( GL_TEXTURE0 );
    glBindSampler( 0, 0 );
    m_textureBindings.front() = {};
    glBindTexture( GL_TEXTURE_2D, m_world.texture );
    glDrawArrays( GL_TRIANGLES, 0, 3 );
    glBindTexture( GL_TEXTURE_2D, 0 );
    glEnable( GL_DEPTH_TEST );
    glUseProgram( m_program );
  }

  auto RendererRich::drawScene( const CameraSubmission& submission,
                                 int width, int height ) -> void
  {
    // Opaque and alpha-tested geometry share the depth-writing pass.
    // Blending is enabled once when the translucent queue is drawn.
    glDisable( GL_BLEND );
    const auto cameraPosition = presentationPosition( submission.m_poseIndex );
    auto cameraProjection = submission.m_squareProjection;
    cameraProjection[ 0 ][ 0 ] *= static_cast< float >( height ) / static_cast< float >( width );
    const bool perspective = cameraProjection[ 3 ][ 3 ] == 0.0F;
    const auto view = cameraView( submission.m_poseIndex );
    std::size_t layers = 1;
    const std::span< const ModelSubmission > allModels{ m_modelSubmissions };
    const auto scene =
        allModels.first( m_insetCamera ? m_insetStart : allModels.size() );
    // The camera rect and its poses are submitted once per tick. When
    // the pixels are available we can also skip their transforms and bones.
    const auto visible = m_insetCached ? scene : allModels;
    prepareSkinning( visible );
    auto& presented = m_presented;
    presented.clear();
    presented.reserve( visible.size() );

    for ( const auto& model : visible )
    {
      auto& buffers = m_modelBuffers.at( model.m_modelId );
      const auto world = entityTransform( model.m_poseIndex );
      presented.push_back(
          { .m_matrix = glm::translate( world, -buffers.m_center ),
            .m_maxDimensionsCenter =
                glm::vec3{ world *
                           glm::vec4{ model.m_maxDimensionsOffset, 1.F } },
            .m_buffers = &buffers,
            .m_opacity = presentationOpacity( model.m_poseIndex ) } );
      if ( model.m_materialOverride.m_materialId != AssetId::None )
        layers = std::max( layers, model.m_materialOverride.m_layerCount );
      else
        for ( const auto& part : buffers.m_parts )
          layers = std::max( layers, part.m_material.m_layerCount );
    }

    glm::vec3 ambient{ m_overviewActive ? 1.F : 0.F };
    auto& lights = m_activeLights;
    auto& lightTransforms = m_lightTransforms;
    auto& shadowMatrices = m_shadowMatrices;
    auto& shadowIndices = m_shadowIndices;
    lights.clear();
    lightTransforms.clear();
    shadowMatrices.clear();
    shadowIndices.clear();

    // Transform each entity's local visual bounds at its presentation pose.
    glm::vec3 lower{ std::numeric_limits< float >::max() };
    glm::vec3 upper{ std::numeric_limits< float >::lowest() };
    bool boundsReady = false;
    const auto worldBounds = [ & ]() -> void
    {
      if ( boundsReady )
        return;

      boundsReady = true;

      for ( std::size_t i = 0; i < scene.size(); ++i )
      {
        const auto& model = scene[ i ];
        const auto center = presented[ i ].m_maxDimensionsCenter;
        const auto half = glm::abs( model.m_maxDimensions ) * 0.5F;
        const auto axes = glm::mat3{ presented[ i ].m_matrix };
        const auto extent = glm::abs( axes[ 0 ] ) * half.x +
                            glm::abs( axes[ 1 ] ) * half.y +
                            glm::abs( axes[ 2 ] ) * half.z;
        lower = glm::min( lower, center - extent );
        upper = glm::max( upper, center + extent );
      }
    };

    constexpr std::array< glm::vec3, 6 > faces{
        glm::vec3{ 1, 0, 0 }, glm::vec3{ -1, 0, 0 },
        glm::vec3{ 0, 1, 0 }, glm::vec3{ 0, -1, 0 },
        glm::vec3{ 0, 0, 1 }, glm::vec3{ 0, 0, -1 } };
    constexpr std::array< glm::vec3, 6 > ups{
        glm::vec3{ 0, -1, 0 }, glm::vec3{ 0, -1, 0 },
        glm::vec3{ 0, 0, 1 }, glm::vec3{ 0, 0, -1 },
        glm::vec3{ 0, -1, 0 }, glm::vec3{ 0, -1, 0 } };

    // The registry supplies a conservative box. Only a light whose sphere
    // reaches the interpolated frustum can affect a camera pixel.
    const auto rows = glm::transpose( cameraProjection * view );
    std::array< glm::vec4, 6 > planes{
        rows[ 3 ] + rows[ 0 ], rows[ 3 ] - rows[ 0 ],
        rows[ 3 ] + rows[ 1 ], rows[ 3 ] - rows[ 1 ],
        rows[ 3 ] + rows[ 2 ], rows[ 3 ] - rows[ 2 ] };
    for ( auto& plane : planes )
      plane /= glm::length( glm::vec3{ plane } );

    for ( const auto& lightSubmission : m_lights )
    {
      const auto& light = lightSubmission.m_light;
      if ( light.m_type == LightType::Ambient )
      {
        ambient += light.m_color * light.m_intensity;
        continue;
      }

      if ( light.m_intensity == 0.0F ||
           ( light.m_type != LightType::Directional && light.m_radius <= 0.0F ) ||
           ( light.m_type == LightType::Spot && light.m_openingAngle <= 0.0F ) )
        continue;

      if ( light.m_type != LightType::Directional )
      {
        const glm::vec4 center{ presentationPosition( lightSubmission.m_poseIndex ), 1.0F };
        if ( perspective && glm::distance( glm::vec3{ center }, cameraPosition ) >
                                hazeDistance + light.m_radius )
          continue;
        if ( std::ranges::any_of( planes, [ & ]( glm::vec4 plane ) -> bool
        {
          return glm::dot( plane, center ) < -light.m_radius;
        } ) )
          continue;
      }

      lights.push_back( &lightSubmission );
      const auto pose = lightSubmission.m_poseIndex;
      auto matrix = glm::mat4_cast( presentationOrientation( pose ) );
      matrix[ 3 ] = glm::vec4{ presentationPosition( pose ), 1.F };
      lightTransforms.push_back( matrix );
      shadowIndices.push_back( -1 );

      if ( !light.m_considersLightBlocking || scene.empty() )
        continue;

      shadowIndices.back() = static_cast< GLint >( shadowMatrices.size() );
      const auto& orientation = lightTransforms.back();
      const glm::vec3 position{ orientation[ 3 ] };
      const glm::vec3 direction{ orientation[ 2 ] };
      const glm::vec3 up{ orientation[ 1 ] };
      const float nearPlane = std::min( 0.05F, light.m_radius * 0.01F );

      switch ( light.m_type )
      {
        case LightType::Point:
        {
          const auto projection = glm::perspectiveRH_NO( 1.570796327F, 1.0F,
                                                          nearPlane, light.m_radius );

          for ( std::size_t i = 0; i < faces.size(); ++i )
            shadowMatrices.push_back( projection *
                glm::lookAtRH( position, position + faces[ i ], ups[ i ] ) );
          break;
        }
        case LightType::Spot:
        {
          const auto projection = glm::perspectiveRH_NO(
              std::min( light.m_openingAngle, 3.13F ), 1.0F,
              nearPlane, light.m_radius );
          shadowMatrices.push_back( projection *
              glm::lookAtRH( position, position + direction, up ) );
          break;
        }
        case LightType::Directional:
        {
          worldBounds();
          shadowMatrices.push_back(
              directionalShadowMatrix( cameraProjection, view, cameraPosition,
                                       direction, up, lower, upper ) );
          break;
        }
        case LightType::Ambient:
          break;
      }
    }

    prepareProgram( layers, lights.size(), shadowMatrices.size() );
    const auto shadowUnit = static_cast< GLuint >( m_textureBindings.size() );
    glActiveTexture( GL_TEXTURE0 + shadowUnit );
    glBindSampler( shadowUnit, 0 );
    // Camera depth follows the live shadows, including at layer zero.
    const auto contactLayer = shadowMatrices.size();
    const bool contact = !m_overviewActive && !scene.empty() &&
                         ( !lights.empty() || ambient != glm::vec3{} );
    if ( contact || !shadowMatrices.empty() )
      prepareShadowMaps( shadowMatrices.size() );

    glUseProgram( m_program );
    glUniform1i( uniform( "uScreen" ), GL_FALSE );
    glUniform1f( uniform( "uOpacity" ), 1.0F );
    glUniform1i( uniform( "uDepthPass" ), GL_TRUE );
    glUniform1i( uniform( "uShadowMaps" ), static_cast< GLint >( shadowUnit ) );

    resetMaterialUnits();

    glActiveTexture( GL_TEXTURE0 + shadowUnit );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_dummyShadowTexture );

    // A cached depth map must match both its projection and its casters.
    const bool redrawShadows =
        !shadowMatrices.empty() &&
        ( m_shadowDirty || shadowMatrices != m_cachedShadowMatrices ||
          std::ranges::any_of(
              scene,
              [ this ]( const auto& model ) -> bool
              {
                return model.m_castsShadow &&
                       ( m_currentPoses[ model.m_poseIndex ].m_boneCount != 0 ||
                         poseVariesWithinTick( model.m_poseIndex ) );
              } ) );

    if ( redrawShadows )
      drawShadowMaps( scene, presented );

    // Use a single-sample depth slice, keeping MSAA on the world. The depth
    // array is still unbound here. No extra texture unit or readback required.
    m_viewProjection = cameraProjection * view;
    glUniform1i( uniform( "uContactLayer" ), -1 );
    if ( contact && contactLayer < m_shadowFramebuffers.size() )
    {
      glBindFramebuffer( GL_FRAMEBUFFER, m_shadowFramebuffers[ contactLayer ] );
      glViewport( 0, 0, shadowSize, shadowSize );
      glDepthMask( GL_TRUE );
      glEnable( GL_DEPTH_TEST );
      glDepthFunc( GL_LESS );
      glClearDepthf( 1.F );
      glClear( GL_DEPTH_BUFFER_BIT );
      drawModels( scene, presented, ModelPass::ContactDepth,
                  perspective ? &cameraPosition : nullptr );
      glUniform1i( uniform( "uContactLayer" ),
                   static_cast< GLint >( contactLayer ) );
      glUniform4f(
          uniform( "uContactScale" ), 1.F / static_cast< float >( width ),
          1.F / static_cast< float >( height ),
          .5F * cameraProjection[ 0 ][ 0 ], .5F * cameraProjection[ 1 ][ 1 ] );
      glUniformMatrix4fv( uniform( "uWorldFromClip" ), 1, GL_FALSE,
                          glm::value_ptr( glm::inverse( m_viewProjection ) ) );
    }

    // The overview and inset are display-space maps, separate from the world.
    if ( !m_overviewActive )
    {
      resizeWorld( width, height );
      glClearColor( .0036F, .005F, .0067F, 1.F );
    }
    glUniform1i( uniform( "uMap" ), m_overviewActive );
    glBindFramebuffer( GL_FRAMEBUFFER, m_overviewActive ? m_overviewFramebuffer
                                                        : m_world.framebuffer );
    glViewport( 0, 0, width, height );
    glDepthMask( GL_TRUE );
    glEnable( GL_DEPTH_TEST );
    glDepthFunc( GL_LESS );
    glClearDepthf( 1.0F );
    glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
    glActiveTexture( GL_TEXTURE0 + shadowUnit );
    glBindSampler( shadowUnit, 0 );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_shadowTexture ? m_shadowTexture : m_dummyShadowTexture );
    glUniform3fv( uniform( "uAmbientLight" ), 1, glm::value_ptr( ambient ) );
    glUniform1i( uniform( "uLightCount" ),
                 static_cast< GLint >( lights.size() ) );

    const glm::vec3 viewDirection{ view[ 0 ][ 2 ], view[ 1 ][ 2 ], view[ 2 ][ 2 ] };
    glUniform3fv( uniform( "uCameraPosition" ), 1, glm::value_ptr( cameraPosition ) );
    glUniform3fv( uniform( "uViewDirection" ), 1, glm::value_ptr( viewDirection ) );
    glUniform1i( uniform( "uPerspective" ), perspective ? GL_TRUE : GL_FALSE );
    glUniform1f( uniform( "uHazeDistance" ), hazeDistance );

    // Local lights alone must never create a sun in an enclosed scene.
    // Sky and mist follow the brightest downward directional light.
    glm::vec3 keyDirection{}, keyRadiance{};
    float strongest = 0.F;

    for ( std::size_t i = 0; i < lights.size(); ++i )
    {
      const auto& light = lights[ i ]->m_light;
      const auto& orientation = lightTransforms[ i ];
      const glm::vec3 position{ orientation[ 3 ] };
      const auto color = light.m_color * light.m_intensity;
      const glm::vec3 direction{ orientation[ 2 ] };

      if ( light.m_type == LightType::Directional && direction.y <= 0.F )
      {
        const auto energy =
            glm::dot( color, glm::vec3{ .2126F, .7152F, .0722F } );
        if ( energy > strongest )
        {
          keyDirection = -direction;
          keyRadiance = color;
          strongest = energy;
        }
      }

      const auto& locations = m_lightUniforms[ i ];
      glUniform1i( locations.m_type, static_cast< GLint >( light.m_type ) );
      glUniform3fv( locations.m_position, 1, glm::value_ptr( position ) );
      glUniform3fv( locations.m_direction, 1, glm::value_ptr( direction ) );
      glUniform3fv( locations.m_color, 1, glm::value_ptr( color ) );
      glUniform1f( locations.m_radius, light.m_radius );
      glUniform1f( locations.m_cone, std::cos( light.m_openingAngle * 0.5F ) );
      glUniform1i( locations.m_shadow, shadowIndices[ i ] );
    }
    glUniform3fv( uniform( "uKeyDirection" ), 1,
                  glm::value_ptr( keyDirection ) );
    glUniform3fv( uniform( "uKeyRadiance" ), 1, glm::value_ptr( keyRadiance ) );

    if ( !shadowMatrices.empty() )
      glUniformMatrix4fv( uniform( "uShadowMatrix[0]" ),
                          static_cast< GLsizei >( shadowMatrices.size() ),
                          GL_FALSE, glm::value_ptr( shadowMatrices.front() ) );
    m_cachedShadowMatrices.swap( shadowMatrices );
    const auto* hazeOrigin = perspective ? &cameraPosition : nullptr;
    if ( !m_overviewActive )
    {
      // Bias depth away from the camera so the original GL_LESS color pass
      // still resolves coplanar surfaces in submission order.
      constexpr float minPixels = 32768.0F;
      const auto pixels = static_cast< float >( width ) * static_cast< float >( height );
      glColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE );
      glEnable( GL_POLYGON_OFFSET_FILL );
      glPolygonOffset( 0.0F, 2.0F );
      drawModels( scene, presented, ModelPass::CameraDepth, hazeOrigin, minPixels / pixels );
      glDisable( GL_POLYGON_OFFSET_FILL );
      glColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
    }
    glUniform1i( uniform( "uDepthPass" ), GL_FALSE );
    // The main color pass contains only opaque (cutoff zero) and masked
    // parts. Keep the hard test on single-sample targets and shadow maps.
    const bool coverage = m_samples > 0 && !m_overviewActive;
    if ( coverage )
    {
      glEnable( GL_SAMPLE_ALPHA_TO_COVERAGE );
      glUniform1i( uniform( "uAlphaToCoverage" ), GL_TRUE );
    }
    drawModels( scene, presented, ModelPass::Color, hazeOrigin );
    if ( coverage )
    {
      glUniform1i( uniform( "uAlphaToCoverage" ), GL_FALSE );
      glDisable( GL_SAMPLE_ALPHA_TO_COVERAGE );
    }
    drawBoxes();

    if ( perspective )
    {
      // Fill only the samples left at clear depth. Use the same interpolated
      // view as the geometry, including the current aspect and lens.
      auto rays = glm::transpose( glm::mat3{ view } );
      rays[ 0 ] /= cameraProjection[ 0 ][ 0 ];
      rays[ 1 ] /= cameraProjection[ 1 ][ 1 ];
      glUseProgram( m_skyProgram );
      glUniform3fv( m_skyAmbient, 1, glm::value_ptr( ambient ) );
      glUniform3fv( m_skyDirection, 1, glm::value_ptr( keyDirection ) );
      glUniform3fv( m_skyRadiance, 1, glm::value_ptr( keyRadiance ) );
      glUniformMatrix3fv( m_skyRays, 1, GL_FALSE, glm::value_ptr( rays ) );
      glBindVertexArray( 0 );
      glDepthFunc( GL_LEQUAL );
      glDrawArrays( GL_TRIANGLES, 0, 3 );
      glDepthFunc( GL_LESS );
      glUseProgram( m_program );
    }

    drawEffects( view, cameraPosition, perspective );
    if ( !m_overviewActive )
    {
      displayWorld();
      glClearColor( .08F, .1F, .12F, 1.F );
    }
    if ( !m_debugSubmissions.empty() && !m_overviewActive )
      drawCollisionMeshes( width, height );

    if ( m_insetCamera )
    {
      const auto pixels =
          m_insetRect * glm::vec4{ static_cast< float >( width ),
                                   static_cast< float >( height ),
                                   static_cast< float >( width ),
                                   static_cast< float >( height ) };
      const auto w =
          std::max( 1, static_cast< int >( std::round( pixels.z ) ) );
      const auto h =
          std::max( 1, static_cast< int >( std::round( pixels.w ) ) );
      const auto x = static_cast< int >( std::round( pixels.x ) );
      const auto y = height - h - static_cast< int >( std::round( pixels.y ) );
      ++m_insetFrames;
      glViewport( x, y, w, h );
      if ( m_insetCached )
      {
        drawCachedInset();
        glViewport( 0, 0, width, height );
        return;
      }
      glEnable( GL_SCISSOR_TEST );
      glScissor( x, y, w, h );
      glDepthMask( GL_TRUE );
      glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
      // Reuse the material and skinning pass, without another shadow pass.
      const auto& inset = m_insetCamera.value();
      const auto insetView = inset.viewMatrix();
      const auto mainViewProjection = m_viewProjection;
      m_viewProjection =
          inset.projectionMatrix( static_cast< float >( w ) /
                                           static_cast< float >( h ) ) *
          insetView;
      glUniform1i( uniform( "uMap" ), GL_TRUE );
      glUniform1i( uniform( "uPerspective" ), GL_FALSE );
      glUniform3f( uniform( "uViewDirection" ), insetView[ 0 ][ 2 ],
                   insetView[ 1 ][ 2 ], insetView[ 2 ][ 2 ] );
      glUniform3f( uniform( "uAmbientLight" ), 1.12F, 1.08F, 1.F );
      glUniform1i( uniform( "uLightCount" ), 0 );
      drawModels( allModels.subspan( m_insetStart ),
                  std::span{ presented }.subspan( m_insetStart ), ModelPass::Color );
      drawEffects( insetView, inset.position(), false, true );
      m_viewProjection = mainViewProjection;
      if ( m_captureInset && x >= 0 && y >= 0 &&
           x <= width - w && y <= height - h )
      {
        cacheInset( x, y, w, h );
        // Composite the HUD over the same resolved samples on every
        // presentation, including the frame that populates the cache.
        drawCachedInset();
      }
      glDisable( GL_SCISSOR_TEST );
      glViewport( 0, 0, width, height );
    }
  }

  auto RendererRich::render( double alpha ) -> void
  {
    // Debug draws the exact simulation pose used by the collision solver.
    m_interpolationAlpha =
        engine::renderer::anyEnabled( m_collisionDebug )
            ? 1.F
            : static_cast< float >( std::clamp( alpha, 0.0, 1.0 ) );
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
    {
      m_insetCached = false;
      emscripten_set_canvas_element_size( "#canvas", width, height );
    }

    // Bound names may have been deleted and reused between frames.
    std::ranges::fill( m_textureBindings, TextureBinding{} );
    glViewport( 0, 0, width, height );
    glEnable( GL_DEPTH_TEST );
    glDisable( GL_CULL_FACE );
    glClearColor( 0.08F, 0.1F, 0.12F, 1.0F );
    if ( m_overviewActive )
    {
      drawOverview( width, height );
      drawScreenQuads( width, height );
      return;
    }
    if ( !m_cameras.empty() )
      drawScene( m_cameras.back(), width, height );
    else
    {
      glBindFramebuffer( GL_FRAMEBUFFER, 0 );
      glDepthMask( GL_TRUE );
      glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
      if ( !m_screenQuads.empty() )
      {
        drawScreenQuads( width, height );
        return;
      }
      prepareProgram( 1, 0, 0 );
      glUseProgram( m_program );
      glUniform1i( uniform( "uDepthPass" ), GL_FALSE );
      resetMaterialUnits();
      const auto shadowUnit = static_cast< GLuint >( m_textureBindings.size() );
      glUniform1i( uniform( "uShadowMaps" ),
                   static_cast< GLint >( shadowUnit ) );
      glActiveTexture( GL_TEXTURE0 + shadowUnit );
      glBindSampler( shadowUnit, 0 );
      glBindTexture( GL_TEXTURE_2D_ARRAY, m_dummyShadowTexture );
    }

    if ( m_performanceMetrics.m_visible )
      drawMetrics( width, height );
    glBindVertexArray( 0 );
    if ( !m_screenQuads.empty() )
      drawScreenQuads( width, height );
  }
}  // namespace renderer
