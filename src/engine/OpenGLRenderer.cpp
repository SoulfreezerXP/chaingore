#include "engine/OpenGLRenderer.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "engine/IsoView.h"
#include "engine/Mesh3D.h"
#include "engine/Model3D.h"
#include "engine/PrimitiveMesh.h"
#include "engine/RenderQueue.h"
#include "engine/TextureStore.h"

namespace engine
{
namespace
{
constexpr auto vertexSource = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
layout(location=3) in vec3 iPosition;
layout(location=8) in mat4 iWorld;
layout(location=4) in vec3 iScale;
layout(location=5) in vec3 iRotation;
layout(location=6) in vec4 iColor;
layout(location=7) in vec4 aVertexColor;
uniform mat4 uViewProjection;
struct Style{vec4 layers;vec4 mapping;vec4 uv;vec4 lighting;vec4 blend;
  vec4 colorRegion;vec4 normalRegion;vec4 baseColor;vec4 wrap;
  vec4 secondaryRegion;vec4 secondaryNormalRegion;vec4 maskRegion;
  vec4 maskMapping;vec4 fade;};
layout(std140) uniform Styles{Style primaryStyle;Style sideStyle;};
flat out highp int vSide;
uniform mat4 uLightMatrix;
out vec4 vShadow;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec4 vVertexColor;
flat out vec4 vColor;
void main(){
  vec3 c=cos(iRotation),s=sin(iRotation);
  mat3 rz=mat3(c.x,s.x,0.,-s.x,c.x,0.,0.,0.,1.);
  mat3 ry=mat3(c.y,0.,-s.y,0.,1.,0.,s.y,0.,c.y);
  mat3 rx=mat3(1.,0.,0.,0.,c.z,s.z,0.,-s.z,c.z);
  mat3 r=rz*ry*rx;
  vWorld=iPosition+r*(aPosition*iScale);
  vNormal=normalize(r*(aNormal/max(iScale,vec3(.001))));
  if(iWorld[3].w==1.){
    vWorld=(iWorld*vec4(aPosition,1.)).xyz;
    vNormal=normalize(transpose(inverse(mat3(iWorld)))*aNormal);
  }
  vUV=aUV;
  vVertexColor=aVertexColor;
  Style style=primaryStyle;
  vSide=0;
  if(primaryStyle.mapping.w>.5&&aNormal.z<.5){style=sideStyle;vSide=1;}
  float rate=style.mapping.z;
  if(style.mapping.y==1.){
    vec3 n=abs(vNormal);
    vUV=(n.z>.5?vWorld.xy:(n.x>.5?vWorld.yz:vWorld.xz))*rate;
  }else if(style.mapping.y==2.&&abs(vNormal.z)>.95)vUV=vWorld.xy*rate;
  else if(style.mapping.y==3.){
    vec3 n=abs(aNormal);
    vec2 span=n.z>.5?iScale.xy:(n.x>.5?iScale.yz:iScale.xz);
    vUV=aUV*max(span*rate,vec2(1.));
  }
  vUV=style.uv.xy+vUV*style.uv.zw;
  vColor=iColor;
  vShadow=uLightMatrix*vec4(vWorld,1.);
  gl_Position=uViewProjection*vec4(vWorld,1.);
})GLSL";
constexpr auto fragmentSource = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in vec4 vVertexColor;
flat in vec4 vColor;
flat in highp int vSide;
uniform sampler2DArray uAlbedo,uNormal,uSecondary,uSecondaryNormal,uBlendMask;
uniform sampler2DArray uSideAlbedo,uSideNormal,uSideSecondary,uSideSecondaryNormal,uSideBlendMask;
uniform bool uNormalEnabled;
struct Style{vec4 layers;vec4 mapping;vec4 uv;vec4 lighting;vec4 blend;
  vec4 colorRegion;vec4 normalRegion;vec4 baseColor;vec4 wrap;
  vec4 secondaryRegion;vec4 secondaryNormalRegion;vec4 maskRegion;
  vec4 maskMapping;vec4 fade;};
layout(std140) uniform Styles{Style primaryStyle;Style sideStyle;};
const float TERRAIN=1.,VERTICAL_BLEND=2.,FLAME=3.,SMOKE=4.,GLASS=5.,STAIN=6.;
vec4 sampleImage(highp sampler2DArray images,vec4 region,float layer,vec2 uv,vec2 wrapMode){
  if(region.z==1.&&region.w==1.){
    vec2 inset=.5/vec2(textureSize(images,0).xy);
    return texture(images,vec3(mix(uv,clamp(uv,inset,1.-inset),wrapMode),layer));
  }
  vec2 logical=mix(fract(uv),clamp(uv,0.,1.),wrapMode);
  return textureLod(images,vec3(region.xy+logical*region.zw,layer),0.);
}
vec4 samplePair(highp sampler2DArray primaryImage,highp sampler2DArray sideImage,
                vec4 region,float layer,vec2 uv,vec2 wrapMode){
  if(vSide==0)return sampleImage(primaryImage,region,layer,uv,wrapMode);
  return sampleImage(sideImage,region,layer,uv,wrapMode);
}
uniform sampler2D uShadow;
in vec4 vShadow;
uniform vec3 uCamera;
uniform vec4 uLightPositions[12];
uniform vec4 uLightColors[12];
uniform int uLightCount;
uniform vec3 uAmbient;
out vec4 outColor;
float visibility(vec3 n,vec3 key){
  vec3 s=vShadow.xyz/vShadow.w*.5+.5;
  if(any(lessThan(s,vec3(0.)))||any(greaterThan(s,vec3(1.)))) return 1.;
  float bias=max(.0006,.002*(1.-max(dot(n,key),0.)));
  vec2 texel=1./vec2(textureSize(uShadow,0));
  float sum=0.;
  for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)
    sum+=step(s.z-bias,texture(uShadow,s.xy+vec2(float(x),float(y))*texel).r);
  return sum/9.;
}
void main(){
  Style style=primaryStyle;
  if(vSide!=0)style=sideStyle;
  float vLayer=style.mapping.x;
  vec4 vLayers=style.layers,vLighting=style.lighting,vBlend=style.blend;
  if(vLayer==FLAME){
    vec2 p=vec2(vUV.x*2.-1.,vUV.y);
    float t=vColor.a;
    // Advect two scales of continuous variation upward through the flame.
    vec2 q=vec2(p.x*3.5,p.y*5.-t*3.1);
    vec2 cell=floor(q),f=fract(q);
    f=f*f*(3.-2.*f);
    vec4 h=fract(sin(vec4(dot(cell,vec2(127.1,311.7)),
      dot(cell+vec2(1,0),vec2(127.1,311.7)),
      dot(cell+vec2(0,1),vec2(127.1,311.7)),
      dot(cell+vec2(1,1),vec2(127.1,311.7))))*43758.5453);
    float n=mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y);
    float fine=sin(p.x*19.+p.y*12.-t*8.+n*5.);
    float y=p.y;
    float drift=(n-.5)*.47*y+.09*sin(y*8.-t*4.)*y;
    float width=.87*pow(max(1.-y,.0),.64);
    float envelope=width-abs(p.x+drift);
    float tips=.73+.18*n+.09*fine;
    float edge=smoothstep(-.035,.13,envelope);
    float top=1.-smoothstep(tips-.10,tips+.035,y);
    float base=smoothstep(0.,.065,y);
    float density=edge*top*base*(.74+.26*n);
    if(density<.015) discard;
    float core=smoothstep(.04,.40,envelope)*(1.-smoothstep(.20,.84,y));
    core=clamp(core*(.70+.30*n),0.,1.);
    vec3 outer=mix(vec3(.64,.065,.008),vec3(1.,.36,.018),edge);
    vec3 flame=mix(outer,vec3(1.,.88,.37),core);
    flame=mix(flame,vec3(1.,.98,.79),smoothstep(.60,.88,core));
    outColor=vec4(flame,density);
    return;
  }
  if(vLayer==SMOKE){
    vec2 p=vUV*2.-1.;
    float r=length(p);
    float detail=.82+.18*sin(p.x*11.+sin(p.y*8.))*cos(p.y*9.);
    float opacity=(1.-smoothstep(.15,1.,r))*detail*vColor.a;
    if(opacity<.012) discard;
    outColor=vec4(vColor.rgb,opacity);
    return;
  }
  if(vLayer==GLASS){
    float edge=1.-smoothstep(.005,.04,min(min(vUV.x,1.-vUV.x),min(vUV.y,1.-vUV.y)));
    float streak=1.-smoothstep(.01,.06,abs(vUV.x+vUV.y*.23-.62));
    outColor=vec4(mix(vColor.rgb,vec3(.8,.94,1.),max(edge,streak*.4)),vColor.a+edge*.25);
    return;
  }
  vec3 N=normalize(vNormal);
  vec3 geometricNormal=N;
  vec3 dp1=dFdx(vWorld),dp2=dFdy(vWorld);
  vec2 du1=dFdx(vUV),du2=dFdy(vUV);
  vec3 T=cross(dp2,N)*du1.x+cross(N,dp1)*du2.x;
  vec3 B=cross(dp2,N)*du1.y+cross(N,dp1)*du2.y;
  float inv=inversesqrt(max(max(dot(T,T),dot(B,B)),1.e-10));
  vec4 texel=vLayers.x<0.?vec4(1.):samplePair(uAlbedo,uSideAlbedo,style.colorRegion,vLayers.x,vUV,style.wrap.xy);
  vec3 bump=vLayers.y<0.?vec3(0.,0.,1.):samplePair(uNormal,uSideNormal,style.normalRegion,vLayers.y,vUV,style.wrap.xy).rgb*2.-1.;
  bump.xy*=vLighting.x;
  vec3 surfaceColor=pow(max(texel.rgb,vec3(0.)),vec3(2.2));
  surfaceColor*=vVertexColor.rgb*style.baseColor.rgb;
  texel.a*=vVertexColor.a*style.baseColor.a;
  if(vLayers.z==0.)texel.a=1.;
  if(vLayers.z==1.&&texel.a<vLayers.w)discard;
  float weight=0.;

  if(vLayer==TERRAIN&&geometricNormal.z>.95){
    // Fade the original courtyard into branching dirt tracks in world space.
    vec2 maskUV=(vWorld.xy+style.maskMapping.xy)/style.maskMapping.zw;
    vec2 world=vWorld.xy;
    float outer=smoothstep(style.fade.x,style.fade.y,max(abs(world.x),abs(world.y)));
    vec2 tracks=abs(world+1.5*sin(world.yx*.14));
    float edge=.26*sin(world.x*3.1)*cos(world.y*2.7);
    float path=1.-smoothstep(1.1,2.4,min(tracks.x,tracks.y)+edge);
    weight=mix(samplePair(uBlendMask,uSideBlendMask,style.maskRegion,vBlend.z,maskUV,vec2(1.)).r,path*.83,outer);
  }else if(vLayer==VERTICAL_BLEND&&abs(geometricNormal.z)<.5){
    // World-aligned wall masks stay fixed when the destructible spans split.
    vec2 maskUV=(vec2(vUV.x,vWorld.z)+style.maskMapping.xy)/style.maskMapping.zw;
    weight=samplePair(uBlendMask,uSideBlendMask,style.maskRegion,vBlend.z,maskUV,vec2(0.,1.)).r;

  }
  if((vLayer==TERRAIN&&geometricNormal.z>.95)||(vLayer==VERTICAL_BLEND&&abs(geometricNormal.z)<.5)){
    vec3 otherColor=samplePair(uSecondary,uSideSecondary,style.secondaryRegion,vBlend.x,vUV,style.wrap.xy).rgb;
    vec3 otherNormal=samplePair(uSecondaryNormal,uSideSecondaryNormal,style.secondaryNormalRegion,vBlend.y,vUV,style.wrap.xy).rgb*2.-1.;
    surfaceColor=mix(surfaceColor,pow(max(otherColor,vec3(0.)),vec3(2.2)),weight);
    otherNormal.xy*=vBlend.w;
    bump=normalize(mix(normalize(bump),normalize(otherNormal),weight));
  }

  if(uNormalEnabled && max(dot(T,T),dot(B,B))>1.e-10) N=normalize(mat3(T*inv,B*inv,N)*bump);
  vec3 base=surfaceColor*pow(max(vColor.rgb,vec3(0.)),vec3(2.2));
  vec3 viewDir=normalize(uCamera-vWorld);
  vec3 key=normalize(vec3(-.6,-.4,1.));
  float shadow=visibility(geometricNormal,key);
  vec3 lit=base*(uAmbient+vec3(.68,.72,.83)*max(dot(N,key),0.)*shadow);
  float gloss=vLighting.y;
  lit+=vec3(gloss)*pow(max(dot(N,normalize(key+viewDir)),0.),24.)*shadow;
  for(int i=0;i<uLightCount;i++){
    vec3 d=uLightPositions[i].xyz-vWorld;
    float dist=length(d);
    float a=max(0.,1.-dist/max(uLightPositions[i].w,.01));
    vec3 L=d/max(dist,.001);
    float diffuse=max(dot(N,L),0.);
    float spec=pow(max(dot(N,normalize(L+viewDir)),0.),20.);
    lit+=(base*diffuse+spec*vLighting.z)*uLightColors[i].rgb*uLightColors[i].w*a*a;
  }
  lit+=vColor.rgb*vColor.a;
  float fog=smoothstep(12.,23.,distance(vWorld.xy,uCamera.xy-vec2(12.,-12.)));
  lit=mix(lit,vec3(.09,.12,.17),fog*.25);
  if(vLayer==STAIN){
    lit=base*(.72+.28*shadow);
  }
  outColor=vec4(pow(clamp(lit,0.,1.),vec3(1./2.2)),texel.a);
})GLSL";

auto compileShader( GLenum type, const char* source ) -> GLuint
{
  const auto shader = glCreateShader( type );
  glShaderSource( shader, 1, &source, nullptr );
  glCompileShader( shader );
  GLint status{};
  glGetShaderiv( shader, GL_COMPILE_STATUS, &status );
  if ( status == GL_FALSE )
  {
    std::array<char, 2048> log{};
    glGetShaderInfoLog( shader, static_cast<GLsizei>( log.size() ), nullptr,
                        log.data() );
    std::cerr << log.data() << '\n';
    glDeleteShader( shader );
    return 0;
  }
  return shader;
}

constexpr int textureSize = 512;
constexpr int layers = 64;
constexpr GLsizei shadowSize = 2048;
constexpr auto depthSource = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
uniform sampler2DArray uAlbedo,uSideAlbedo;
uniform bool uMaskEnabled;
struct Style{vec4 layers;vec4 mapping;vec4 uv;vec4 lighting;vec4 blend;
  vec4 colorRegion;vec4 normalRegion;vec4 baseColor;vec4 wrap;
  vec4 secondaryRegion;vec4 secondaryNormalRegion;vec4 maskRegion;
  vec4 maskMapping;vec4 fade;};
layout(std140) uniform Styles{Style primaryStyle;Style sideStyle;};
in vec2 vUV;
in vec4 vVertexColor;
flat in highp int vSide;
float opacityAt(highp sampler2DArray image,Style style){
  vec4 region=style.colorRegion;
  if(region.z==1.&&region.w==1.){
    vec2 inset=.5/vec2(textureSize(image,0).xy);
    vec2 uv=mix(vUV,clamp(vUV,inset,1.-inset),style.wrap.xy);
    return texture(image,vec3(uv,style.layers.x)).a;
  }
  vec2 uv=mix(fract(vUV),clamp(vUV,0.,1.),style.wrap.xy);
  return textureLod(image,vec3(region.xy+uv*region.zw,style.layers.x),0.).a;
}
void main(){
  if(!uMaskEnabled)return;
  Style style=primaryStyle;
  if(vSide!=0)style=sideStyle;
  float opacity=vVertexColor.a*style.baseColor.a;
  if(style.layers.x>=0.)
    opacity*=(vSide==0?opacityAt(uAlbedo,style):opacityAt(uSideAlbedo,style));
  if(opacity<style.layers.w)discard;
}
)GLSL";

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

OpenGLRenderer::~OpenGLRenderer() = default;

auto OpenGLRenderer::initializeBatch( Batch& batch,
                                      const Mesh3D& geometry ) -> void
{
  batch.vertexCount = static_cast<GLsizei>( geometry.vertices.size() );
  glGenVertexArrays( 1, &batch.vao );
  glGenBuffers( 1, &batch.vertices );
  glGenBuffers( 1, &batch.instances );
  glBindVertexArray( batch.vao );
  glBindBuffer( GL_ARRAY_BUFFER, batch.vertices );
  glBufferData( GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>( geometry.vertices.size() * sizeof( Vertex3D ) ),
                geometry.vertices.data(), GL_STATIC_DRAW );
  const auto stride = static_cast<GLsizei>( sizeof( Vertex3D ) );
  glEnableVertexAttribArray( 0 );
  glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, stride,
                         std::bit_cast<const void*>( offsetof( Vertex3D, position ) ) );
  glEnableVertexAttribArray( 1 );
  glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, stride,
                         std::bit_cast<const void*>( offsetof( Vertex3D, normal ) ) );
  glEnableVertexAttribArray( 2 );
  glVertexAttribPointer( 2, 2, GL_FLOAT, GL_FALSE, stride,
                         std::bit_cast<const void*>( offsetof( Vertex3D, uv ) ) );
  glEnableVertexAttribArray( 7 );
  glVertexAttribPointer( 7, 4, GL_FLOAT, GL_FALSE, stride,
                         std::bit_cast<const void*>( offsetof( Vertex3D, color ) ) );
  if ( !geometry.indices.empty() )
  {
    glGenBuffers( 1, &batch.indices );
    glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, batch.indices );
    glBufferData( GL_ELEMENT_ARRAY_BUFFER,
                  static_cast<GLsizeiptr>( geometry.indices.size() *
                                          sizeof( std::uint32_t ) ),
                  geometry.indices.data(), GL_STATIC_DRAW );
    batch.indexCount = static_cast<GLsizei>( geometry.indices.size() );
  }
  glBindBuffer( GL_ARRAY_BUFFER, batch.instances );
  // Allocate instance storage on demand, rather than reserving 60000 for every
  // model part.
  constexpr std::array offsets{
      offsetof( Instance, position ),
      offsetof( Instance, scale ),
      offsetof( Instance, rotation ),
      offsetof( Instance, color ),
      offsetof( Instance, world ),
      offsetof( Instance, world ) + sizeof( glm::vec4 ),
      offsetof( Instance, world ) + 2U * sizeof( glm::vec4 ),
      offsetof( Instance, world ) + 3U * sizeof( glm::vec4 ) };
  for ( GLuint i = 0; i < offsets.size(); ++i )
  {
    const auto location = i + ( i < 4U ? 3U : 4U );
    glEnableVertexAttribArray( location );
    glVertexAttribPointer( location, i < 3U ? 3 : 4, GL_FLOAT, GL_FALSE,
                           static_cast<GLsizei>( sizeof( Instance ) ),
                           std::bit_cast<const void*>( offsets[ i ] ) );
    glVertexAttribDivisor( location, 1 );
  }
  glBindVertexArray( 0 );
}

auto OpenGLRenderer::drawBatch( const Batch& batch,
                                std::span<const Instance> instances ) -> void
{
  if ( instances.empty() )
  {
    return;
  }
  const auto count = instances.size();
  if ( count >
       static_cast<std::size_t>( std::numeric_limits<GLsizeiptr>::max() ) /
           sizeof( Instance ) )
  {
    std::cerr << "Instance buffer exceeds GL address space\n";
    return;
  }
  glBindVertexArray( batch.vao );
  glBindBuffer( GL_ARRAY_BUFFER, batch.instances );
  if ( count > batch.instanceCapacity )
  {
    glBufferData( GL_ARRAY_BUFFER,
                  static_cast<GLsizeiptr>( count * sizeof( Instance ) ),
                  instances.data(), GL_STREAM_DRAW );
    batch.instanceCapacity = count;
  }
  else
  {
    glBufferSubData( GL_ARRAY_BUFFER, 0,
                     static_cast<GLsizeiptr>( count * sizeof( Instance ) ),
                     instances.data() );
  }
  if ( batch.indexCount > 0 )
    glDrawElementsInstanced( GL_TRIANGLES, batch.indexCount, GL_UNSIGNED_INT,
                             nullptr, static_cast<GLsizei>( count ) );
  else
    glDrawArraysInstanced( GL_TRIANGLES, 0, batch.vertexCount,
                           static_cast<GLsizei>( count ) );
}

auto OpenGLRenderer::initializeModel( ModelID id ) -> bool
{
  if ( id >= m_resources.size() || !m_resources.at( id ) ) return false;
  ModelParts parts;
  for ( const auto& mesh : m_resources.at( id )->meshes )
  {
    auto& part = parts.emplace_back();
    part.material = &mesh.material;
    initializeBatch( part.batch, mesh.geometry );
  }
  if ( glGetError() != GL_NO_ERROR )
  {
    for ( auto& part : parts )
    {
      glDeleteVertexArrays( 1, &part.batch.vao );
      glDeleteBuffers( 1, &part.batch.vertices );
      glDeleteBuffers( 1, &part.batch.indices );
      glDeleteBuffers( 1, &part.batch.instances );
    }
    std::cerr << "Mesh upload failed for resource " << id << '\n';
    return false;
  }
  m_meshUploads += parts.size();
  m_models.emplace( id, std::move( parts ) );
  return true;
}

auto OpenGLRenderer::gpuTexture( TextureID id ) -> GPUTexture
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
  GPUTexture result;
  glActiveTexture( GL_TEXTURE0 );
  if ( !m_tiles )
  {
    GLint available{};
    glGetIntegerv( GL_MAX_ARRAY_TEXTURE_LAYERS, &available );
    if ( available < layers ) return {};
    glGenTextures( 1, &m_tiles );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_tiles );
    glTexStorage3D( GL_TEXTURE_2D_ARRAY, 10, GL_RGBA8, textureSize, textureSize,
                    layers );
    setArrayParameters( true );
    if ( glGetError() != GL_NO_ERROR )
    {
      glDeleteTextures( 1, &m_tiles );
      m_tiles = 0;
      return {};
    }
  }
  if ( w == textureSize && h == textureSize && m_nextLayer < layers )
  {
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_tiles );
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
        glBindTexture( GL_TEXTURE_2D_ARRAY, item.handle );
        glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, width, height, 1 );
        setArrayParameters( false );
        if ( glGetError() != GL_NO_ERROR )
        {
          glDeleteTextures( 1, &item.handle );
          return {};
        }
      }
      page = &m_texturePages.emplace_back( item );
    }
    glBindTexture( GL_TEXTURE_2D_ARRAY, page->handle );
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
auto OpenGLRenderer::generateMipmaps() -> void
{
  if ( !m_dirty ) return;
  glActiveTexture( GL_TEXTURE0 );
  glBindTexture( GL_TEXTURE_2D_ARRAY, m_tiles );
  glGenerateMipmap( GL_TEXTURE_2D_ARRAY );
  m_dirty = false;
}

auto OpenGLRenderer::resolveMaterial( const Material& material )
    -> std::optional<MaterialBinding>
{
  const std::array references{ material.albedo, material.normalMap,
                               material.secondary, material.secondaryNormal,
                               material.mask };
  std::array<GPUTexture, 5> textures{};
  for ( std::size_t i = 0; i < references.size(); ++i )
  {
    if ( !references.at( i ) ) continue;
    textures.at( i ) = gpuTexture( references.at( i )->id() );
    if ( !textures.at( i ).handle ) return {};
  }
  const auto layer = [ & ]( std::size_t i ) -> float
  {
    const auto& texture = textures.at( i );
    return texture.handle ? static_cast<float>( texture.layer ) : -1.F;
  };
  return MaterialBinding{
      .style = { .layers = { layer( 0 ), layer( 1 ),
                             static_cast<float>( material.alphaMode ), material.alphaCutoff },
                 .mapping = { static_cast<float>( material.technique ),
                              static_cast<float>( material.projection ), material.frequency,
                              material.side ? 1.F : 0.F },
                 .uv = material.uv,
                 .lighting = { material.normalScale, material.gloss, material.specular, 0 },
                 .blend = { layer( 2 ), layer( 3 ), layer( 4 ), material.secondaryStrength },
                 .colorRegion = textures.at( 0 ).region,
                 .normalRegion = textures.at( 1 ).region,
                 .baseColor = material.baseColor,
                 .wrap = { material.clampU ? 1.F : 0.F, material.clampV ? 1.F : 0.F, 0, 0 },
                 .secondaryRegion = textures.at( 2 ).region,
                 .secondaryNormalRegion = textures.at( 3 ).region,
                 .maskRegion = textures.at( 4 ).region,
                 .maskMapping = material.maskMapping,
                 .fade = { material.blendFade, 0, 0 } },
      .textures = textures };
}

auto OpenGLRenderer::bindMaterial( const Material& material ) -> bool
{
  const auto primary = resolveMaterial( material );
  if ( !primary )
  {
    std::cerr << "Material texture upload failed\n";
    return false;
  }
  std::optional<MaterialBinding> side;
  if ( material.side )
  {
    if ( *material.side >= m_surfaces.size() ) return false;
    side = resolveMaterial( m_surfaces.at( *material.side ) );
    if ( !side ) return false;
  }
  generateMipmaps();
  const std::array styles{ primary->style, side ? side->style : Binding{} };
  glBindBuffer( GL_UNIFORM_BUFFER, m_styles );
  glBufferSubData( GL_UNIFORM_BUFFER, 0,
                   static_cast<GLsizeiptr>( sizeof( styles ) ), styles.data() );
  constexpr std::array<GLenum, 5> primaryUnits{ GL_TEXTURE0, GL_TEXTURE1,
      GL_TEXTURE3, GL_TEXTURE4, GL_TEXTURE5 };
  constexpr std::array<GLenum, 5> sideUnits{ GL_TEXTURE6, GL_TEXTURE7,
      GL_TEXTURE8, GL_TEXTURE9, GL_TEXTURE10 };
  const auto bind = [ this ]( const std::array<GPUTexture, 5>& textures,
                        const std::array<GLenum, 5>& units ) -> void
  {
    for ( std::size_t i = 0; i < textures.size(); ++i )
    {
      const auto handle = textures.at( i ).handle;
      glActiveTexture( units.at( i ) );
      glBindTexture( GL_TEXTURE_2D_ARRAY, handle ? handle : m_fallbackTexture );
    }
  };
  bind( primary->textures, primaryUnits );
  bind( side ? side->textures : std::array<GPUTexture, 5>{}, sideUnits );
  return true;
}

auto OpenGLRenderer::bindSurface( MaterialID id ) -> bool
{
  if ( id >= m_surfaces.size() )
  {
    std::cerr << "Unknown material " << id << '\n';
    return false;
  }
  return bindMaterial( m_surfaces.at( id ) );
}

auto OpenGLRenderer::prepareTextures( const RenderQueue& queue ) -> void
{
  // Resolve only materials submitted in this frame, before generating
  // mipmaps. Repeated resolution hits the virtual-ID cache.
  const auto prepare = [ this ]( const Material& material ) -> void
  {
    static_cast<void>( resolveMaterial( material ) );
    if ( material.side && *material.side < m_surfaces.size() )
      static_cast<void>( resolveMaterial( m_surfaces.at( *material.side ) ) );
  };
  std::set<MaterialID> used;
  for ( const auto* groups : { &queue.boxes(), &queue.spheres(), &queue.particles() } )
    for ( const auto& entry : *groups )
      if ( !entry.second.empty() ) used.insert( entry.first );
  for ( const auto* instances : { &queue.quads(), &queue.transparent() } )
    for ( const auto& instance : *instances ) used.insert( instance.material );
  for ( const auto id : used )
    if ( id < m_surfaces.size() ) prepare( m_surfaces.at( id ) );
  const auto models = [ & ]( const OpaqueInstances& batches, bool shadowOnly ) -> void
  {
    for ( std::size_t id = 0; id < batches.models.size(); ++id )
    {
      if ( batches.models.at( id ).empty() || id >= m_resources.size() ||
           !m_resources.at( id ) ) continue;
      for ( const auto& part : m_resources.at( id )->meshes )
        if ( !shadowOnly || part.material.alphaMode == AlphaMode::Mask )
          prepare( part.material );
    }
  };
  models( queue.visible(), false );
  models( queue.shadowCasters(), true );
  generateMipmaps();
}

auto OpenGLRenderer::drawPrimitiveBatches( const Batch& batch,
                                            const PrimitiveBatches& groups,
                                            bool depth ) -> void
{
  for ( const auto& entry : groups )
  {
    if ( entry.second.empty() || ( !depth && !bindSurface( entry.first ) ) ) continue;
    drawBatch( batch, entry.second );
  }
}

auto OpenGLRenderer::drawOrderedPrimitives( const Batch& batch,
                                             std::span<const Instance> instances ) -> void
{
  for ( std::size_t start = 0; start < instances.size(); )
  {
    const auto material = instances[ start ].material;
    auto end = start + 1U;
    while ( end < instances.size() && instances[ end ].material == material ) ++end;
    if ( bindSurface( material ) ) drawBatch( batch, instances.subspan( start, end - start ) );
    start = end;
  }
}

auto OpenGLRenderer::drawModels( const OpaqueInstances& batches, bool depth )
    -> void
{
  for ( std::size_t id = 0; id < batches.models.size(); ++id )
  {
    const auto& instances = batches.models.at( id );
    if ( instances.empty() ||
         ( !m_models.contains( id ) && !initializeModel( id ) ) )
      continue;
    for ( const auto& part : m_models.at( id ) )
    {
      const auto& mat = *part.material;
      if ( mat.alphaMode == AlphaMode::Blend ) continue;
      const bool mask = depth && mat.alphaMode == AlphaMode::Mask;
      if ( ( !depth || mask ) && !bindMaterial( mat ) ) continue;
      if ( mask ) glUniform1i( m_maskEnabled, 1 );
      drawBatch( part.batch, instances );
      if ( mask ) glUniform1i( m_maskEnabled, 0 );
    }
  }
}

auto OpenGLRenderer::drawTransparent( const RenderQueue& queue,
                                      glm::vec3 direction ) -> void
{
  struct Item
  {
    const Instance* instance;
    const ModelPart* part;
    float depth;
  };
  std::vector<Item> items;
  const auto append = [ & ]( const Instance& instance,
                             const ModelPart* part ) -> void
  {
    items.push_back( { .instance = &instance, .part = part,
                       .depth = glm::dot( instance.position, direction ) } );
  };
  for ( const auto& instance : queue.transparent() ) append( instance, nullptr );
  const auto& models = queue.visible().models;
  for ( std::size_t id = 0; id < models.size(); ++id )
  {
    if ( models.at( id ).empty() ) continue;
    const auto found = m_models.find( id );
    if ( found == m_models.end() ) continue;
    for ( const auto& part : found->second )
    {
      if ( part.material->alphaMode != AlphaMode::Blend ) continue;
      for ( const auto& instance : models.at( id ) ) append( instance, &part );
    }
  }
  std::ranges::stable_sort( items, {}, &Item::depth );
  std::vector<Instance> run;
  for ( std::size_t start = 0; start < items.size(); )
  {
    const auto* part = items.at( start ).part;
    const auto material = items.at( start ).instance->material;
    run.clear();
    do
    {
      run.push_back( *items.at( start++ ).instance );
    } while ( start < items.size() && items.at( start ).part == part &&
              ( part || items.at( start ).instance->material == material ) );
    if ( part )
    {
      if ( bindMaterial( *part->material ) ) drawBatch( part->batch, run );
    }
    else if ( bindSurface( material ) )
      drawBatch( m_quad, run );
  }
}

auto OpenGLRenderer::initialize() -> bool
{
  const auto vs = compileShader( GL_VERTEX_SHADER, vertexSource );
  const auto fs = compileShader( GL_FRAGMENT_SHADER, fragmentSource );
  if ( vs == 0 || fs == 0 )
  {
    glDeleteShader( vs );
    glDeleteShader( fs );
    return false;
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
    std::array<char, 2048> log{};
    glGetProgramInfoLog( m_program, static_cast<GLsizei>( log.size() ), nullptr,
                         log.data() );
    std::cerr << log.data() << '\n';
    return false;
  }
  glUseProgram( m_program );
  m_viewProjection = glGetUniformLocation( m_program, "uViewProjection" );
  m_camera = glGetUniformLocation( m_program, "uCamera" );
  m_lightPositions = glGetUniformLocation( m_program, "uLightPositions[0]" );
  m_lightColors = glGetUniformLocation( m_program, "uLightColors[0]" );
  m_lightCount = glGetUniformLocation( m_program, "uLightCount" );
  m_ambient = glGetUniformLocation( m_program, "uAmbient" );
  constexpr std::array samplerNames{ "uAlbedo", "uNormal", "uShadow",
      "uSecondary", "uSecondaryNormal", "uBlendMask", "uSideAlbedo",
      "uSideNormal", "uSideSecondary", "uSideSecondaryNormal", "uSideBlendMask" };
  for ( std::size_t unit = 0; unit < samplerNames.size(); ++unit )
    glUniform1i( glGetUniformLocation( m_program, samplerNames.at( unit ) ),
                 static_cast<GLint>( unit ) );
  // A complete neutral array keeps unused sampler bindings valid in WebGL.
  glGenTextures( 1, &m_fallbackTexture );
  constexpr std::array<std::uint8_t, 4> white{ 255, 255, 255, 255 };
  glActiveTexture( GL_TEXTURE0 );
  glBindTexture( GL_TEXTURE_2D_ARRAY, m_fallbackTexture );
  glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, 1, 1, 1 );
  glTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, 1, 1, 1,
                   GL_RGBA, GL_UNSIGNED_BYTE, white.data() );
  setArrayParameters( false );
  for ( const auto unit : { GL_TEXTURE1, GL_TEXTURE3, GL_TEXTURE4, GL_TEXTURE5,
                           GL_TEXTURE6, GL_TEXTURE7, GL_TEXTURE8, GL_TEXTURE9,
                           GL_TEXTURE10 } )
  {
    glActiveTexture( static_cast<GLenum>( unit ) );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_fallbackTexture );
  }
  m_normalEnabled = glGetUniformLocation( m_program, "uNormalEnabled" );
  glGenBuffers( 1, &m_styles );
  glBindBuffer( GL_UNIFORM_BUFFER, m_styles );
  const std::array<Binding, 2> initialStyles{};
  glBufferData( GL_UNIFORM_BUFFER,
                static_cast<GLsizeiptr>( sizeof( initialStyles ) ),
                initialStyles.data(), GL_DYNAMIC_DRAW );
  glBindBufferBase( GL_UNIFORM_BUFFER, 0, m_styles );
  glUniformBlockBinding( m_program,
                         glGetUniformBlockIndex( m_program, "Styles" ), 0 );

  initializeBatch( m_box, boxMesh() );
  initializeBatch( m_sphere, sphereMesh() );
  initializeBatch( m_quad, quadMesh() );
  initializeBatch( m_particle, sphereMesh( 4, 6 ) );
  const auto dvs = compileShader( GL_VERTEX_SHADER, vertexSource );
  const auto dfs = compileShader( GL_FRAGMENT_SHADER, depthSource );
  if ( dvs == 0 || dfs == 0 )
  {
    glDeleteShader( dvs );
    glDeleteShader( dfs );
    return false;
  }
  m_depthProgram = glCreateProgram();
  glAttachShader( m_depthProgram, dvs );
  glAttachShader( m_depthProgram, dfs );
  glLinkProgram( m_depthProgram );
  glDeleteShader( dvs );
  glDeleteShader( dfs );
  glGetProgramiv( m_depthProgram, GL_LINK_STATUS, &linked );
  if ( linked == GL_FALSE )
  {
    return false;
  }
  glUniformBlockBinding( m_depthProgram,
                         glGetUniformBlockIndex( m_depthProgram, "Styles" ), 0 );
  glUseProgram( m_depthProgram );
  m_maskEnabled = glGetUniformLocation( m_depthProgram, "uMaskEnabled" );
  glUniform1i( m_maskEnabled, 0 );
  glUniform1i( glGetUniformLocation( m_depthProgram, "uAlbedo" ), 0 );
  glUniform1i( glGetUniformLocation( m_depthProgram, "uSideAlbedo" ), 6 );
  glUseProgram( m_program );
  m_depthMatrix = glGetUniformLocation( m_depthProgram, "uViewProjection" );
  m_lightMatrix = glGetUniformLocation( m_program, "uLightMatrix" );
  glGenTextures( 1, &m_shadowTexture );
  glActiveTexture( GL_TEXTURE2 );
  glBindTexture( GL_TEXTURE_2D, m_shadowTexture );
  glTexStorage2D( GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, shadowSize,
                  shadowSize );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
  glGenFramebuffers( 1, &m_shadowFramebuffer );
  glBindFramebuffer( GL_FRAMEBUFFER, m_shadowFramebuffer );
  glFramebufferTexture2D( GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D,
                          m_shadowTexture, 0 );
  constexpr GLenum none = GL_NONE;
  glDrawBuffers( 1, &none );
  glReadBuffer( GL_NONE );
  const auto complete =
      glCheckFramebufferStatus( GL_FRAMEBUFFER ) == GL_FRAMEBUFFER_COMPLETE;
  glBindFramebuffer( GL_FRAMEBUFFER, 0 );
  if ( !complete || glGetError() != GL_NO_ERROR )
  {
    std::cerr << "Shadow framebuffer initialization failed\n";
    return false;
  }
  glEnable( GL_DEPTH_TEST );
  glDepthFunc( GL_LEQUAL );
  glDisable( GL_CULL_FACE );
  glViewport( 0, 0, 1024, 768 );
  return true;
}

auto OpenGLRenderer::render( const RenderQueue& renderQueue ) -> void
{
  const auto center = renderQueue.camera();
  const auto key = glm::normalize( IsoView::sun );
  const IsoView view{ center, renderQueue.aspectRatio() };
  const auto half = view.halfExtent();
  const auto shadowHalf = std::max( 15.0F, half.x + 4.2F );
  const auto lightMatrix =
      glm::ortho( -shadowHalf, shadowHalf, -shadowHalf, shadowHalf, .1F,
                  70.0F ) *
      glm::lookAt( center + key * 30.0F, center, glm::vec3{ 0, 0, 1 } );
  glBindFramebuffer( GL_FRAMEBUFFER, m_shadowFramebuffer );
  glViewport( 0, 0, shadowSize, shadowSize );
  glClear( GL_DEPTH_BUFFER_BIT );
  const auto previousTextureUploads = m_textureUploads;
  const auto previousMeshUploads = m_meshUploads;
  prepareTextures( renderQueue );
  glUseProgram( m_depthProgram );
  glUniformMatrix4fv( m_depthMatrix, 1, GL_FALSE,
                      glm::value_ptr( lightMatrix ) );
  glEnable( GL_POLYGON_OFFSET_FILL );
  glPolygonOffset( 1.5F, 2.0F );
  drawPrimitiveBatches( m_box, renderQueue.boxes(), true );
  drawPrimitiveBatches( m_sphere, renderQueue.spheres(), true );
  drawModels( renderQueue.visible(), true );
  const auto& casters = renderQueue.shadowCasters();
  drawPrimitiveBatches( m_box, casters.boxes, true );
  drawPrimitiveBatches( m_sphere, casters.spheres, true );
  drawModels( casters, true );
  glDisable( GL_POLYGON_OFFSET_FILL );
  glBindFramebuffer( GL_FRAMEBUFFER, 0 );
  glViewport( 0, 0, renderQueue.width(), renderQueue.height() );
  glClearColor( .035F, .044F, .06F, 1.0F );
  glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
  glUseProgram( m_program );
  glUniform1i( m_normalEnabled, renderQueue.normalMapping() ? 1 : 0 );
  glUniformMatrix4fv( m_lightMatrix, 1, GL_FALSE,
                      glm::value_ptr( lightMatrix ) );
  const auto eye = center + IsoView::eyeOffset;
  const auto matrix =
      glm::ortho( -half.x, half.x, -half.y, half.y, .1F, 65.0F ) *
      glm::lookAt( eye, center, glm::vec3{ 0, 0, 1 } );
  glUniformMatrix4fv( m_viewProjection, 1, GL_FALSE, glm::value_ptr( matrix ) );
  glUniform3fv( m_camera, 1, glm::value_ptr( eye ) );
  std::array<glm::vec4, maxPointLights> positions{};
  std::array<glm::vec4, maxPointLights> colors{};
  for ( std::size_t i = 0; i < positions.size(); ++i )
  {
    positions[ i ] = renderQueue.lights()[ i ].positionRadius;
    colors[ i ] = renderQueue.lights()[ i ].colorStrength;
  }
  const auto ambient = renderQueue.ambient();
  glUniform3fv( m_ambient, 1, glm::value_ptr( ambient ) );
  glUniform1i( m_lightCount, static_cast<GLint>( renderQueue.lightCount() ) );
  glUniform4fv( m_lightPositions, static_cast<GLsizei>( positions.size() ),
                glm::value_ptr( positions.front() ) );
  glUniform4fv( m_lightColors, static_cast<GLsizei>( colors.size() ),
                glm::value_ptr( colors.front() ) );

  drawPrimitiveBatches( m_box, renderQueue.boxes(), false );
  drawPrimitiveBatches( m_sphere, renderQueue.spheres(), false );
  drawModels( renderQueue.visible(), false );
  drawPrimitiveBatches( m_particle, renderQueue.particles(), false );
  glEnable( GL_BLEND );
  glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
  glDepthMask( GL_FALSE );
  drawOrderedPrimitives( m_quad, renderQueue.quads() );
  drawTransparent( renderQueue, glm::normalize( eye - center ) );
  glDepthMask( GL_TRUE );
  glDisable( GL_BLEND );
  glBindVertexArray( 0 );
  if ( previousTextureUploads != m_textureUploads || previousMeshUploads != m_meshUploads )
    std::cout << "GPU uploads: " << m_meshUploads << " meshes, "
              << m_textureUploads << " textures, " << m_texturePages.size()
              << " packed pages\n";
}

auto OpenGLRenderer::terminate() -> void
{
  for ( const auto* batch : { &m_box, &m_sphere, &m_quad, &m_particle } )
  {
    glDeleteVertexArrays( 1, &batch->vao );
    glDeleteBuffers( 1, &batch->vertices );
    glDeleteBuffers( 1, &batch->instances );
  }
  for ( auto& entry : m_models )
  {
    for ( auto& part : entry.second )
    {
      glDeleteVertexArrays( 1, &part.batch.vao );
      glDeleteBuffers( 1, &part.batch.vertices );
      glDeleteBuffers( 1, &part.batch.indices );
      glDeleteBuffers( 1, &part.batch.instances );
    }
  }
  m_models.clear();
  for ( const auto& page : m_texturePages )
    if ( page.handle != m_tiles ) glDeleteTextures( 1, &page.handle );
  m_texturePages.clear();
  m_gpuTextures.clear();
  glDeleteTextures( 1, &m_tiles );
  glDeleteTextures( 1, &m_fallbackTexture );
  m_fallbackTexture = 0;
  glDeleteBuffers( 1, &m_styles );
  glDeleteProgram( m_program );
  glDeleteProgram( m_depthProgram );
  glDeleteFramebuffers( 1, &m_shadowFramebuffer );
  glDeleteTextures( 1, &m_shadowTexture );
  m_box = {};
  m_sphere = {};
  m_quad = {};
  m_particle = {};
  m_depthProgram = 0;
  m_shadowFramebuffer = 0;
  m_shadowTexture = 0;
  m_styles = 0;
  m_tiles = 0;
  m_nextLayer = 0;
  m_dirty = false;
  m_textureUploads = 0;
  m_meshUploads = 0;
  m_program = 0;
}
}  // namespace engine
