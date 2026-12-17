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
#include <numbers>
#include <utility>
#include <vector>

#include "engine/IsoView.h"
#include "engine/Mesh3D.h"
#include "engine/Model3D.h"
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
layout(location=5) in vec4 iRotationMaterial;
layout(location=6) in vec4 iColor;
layout(location=7) in vec4 aVertexColor;
uniform mat4 uViewProjection;
struct Style{vec4 layers;vec4 mapping;vec4 uv;vec4 lighting;vec4 blend;vec4 colorRegion;vec4 normalRegion;};
layout(std140) uniform Styles{Style styles[96];};
uniform bool uModelStyle;
uniform vec4 uModelUV,uModelLighting,uModelLayers;
flat out vec4 vLayers,vLighting,vBlend,vColorRegion,vNormalRegion;
uniform mat4 uLightMatrix;
out vec4 vShadow;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec4 vVertexColor;
flat out vec4 vColor;
flat out float vLayer;
void main(){
  vec3 c=cos(iRotationMaterial.xyz),s=sin(iRotationMaterial.xyz);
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
  if(uModelStyle){
    vLayer=0.;vColorRegion=vec4(0.);vNormalRegion=vec4(0.);
    vUV=uModelUV.xy+aUV*uModelUV.zw;
    vLayers=uModelLayers;vLighting=uModelLighting;vBlend=vec4(0.);
  }else{
    Style style=styles[int(iRotationMaterial.w)];
    if(style.mapping.w>=0.&&aNormal.z<.5)style=styles[int(style.mapping.w)];
    vColorRegion=style.colorRegion;vNormalRegion=style.normalRegion;vLayers=style.layers;vLighting=style.lighting;vBlend=style.blend;
    vLayer=style.mapping.x;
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
  }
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
flat in float vLayer;
uniform sampler2DArray uAlbedo;
uniform sampler2DArray uNormal;
uniform bool uNormalEnabled;
flat in vec4 vLayers,vLighting,vBlend,vColorRegion,vNormalRegion;
uniform bool uModelStyle;
uniform vec4 uModelBase,uModelWrap,uModelColorRegion,uModelNormalRegion;
const float TERRAIN=1.,VERTICAL_BLEND=2.,FLAME=3.,SMOKE=4.,GLASS=5.,STAIN=6.;
vec4 sampleImage(highp sampler2DArray images,vec4 region,float layer){
  vec2 mode=uModelStyle?uModelWrap.xy:vec2(0.);
  if(region.z==1.&&region.w==1.){
    vec2 uv=mix(vUV,clamp(vUV,uModelWrap.zw,1.-uModelWrap.zw),mode);
    return texture(images,vec3(uv,layer));
  }
  vec2 logical=mix(fract(vUV),clamp(vUV,0.,1.),mode);
  return textureLod(images,vec3(region.xy+logical*region.zw,layer),0.);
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
  vec4 texel=vLayers.x<0.?vec4(1.):sampleImage(uAlbedo,uModelStyle?uModelColorRegion:vColorRegion,vLayers.x);
  vec3 bump=vLayers.y<0.?vec3(0.,0.,1.):sampleImage(uNormal,uModelStyle?uModelNormalRegion:vNormalRegion,vLayers.y).rgb*2.-1.;
  bump.xy*=vLighting.x;
  vec3 surfaceColor=pow(max(texel.rgb,vec3(0.)),vec3(2.2));
  if(uModelStyle){
    surfaceColor*=vVertexColor.rgb*uModelBase.rgb;
    texel.a*=vVertexColor.a*uModelBase.a;
    if(vLayers.z==0.)texel.a=1.;
    if(vLayers.z==1.&&texel.a<vLayers.w)discard;
  }
  float weight=0.;

  if(vLayer==TERRAIN&&geometricNormal.z>.95){
    // Fade the original courtyard into branching dirt tracks in world space.
    vec2 maskUV=clamp((vWorld.xy+25.)/50.,vec2(.5/512.),vec2(511.5/512.));
    vec2 world=vWorld.xy;
    float outer=smoothstep(17.,25.,max(abs(world.x),abs(world.y)));
    vec2 tracks=abs(world+1.5*sin(world.yx*.14));
    float edge=.26*sin(world.x*3.1)*cos(world.y*2.7);
    float path=1.-smoothstep(1.1,2.4,min(tracks.x,tracks.y)+edge);
    weight=mix(texture(uAlbedo,vec3(maskUV,vBlend.z)).r,path*.83,outer);
  }else if(vLayer==VERTICAL_BLEND&&abs(geometricNormal.z)<.5){
    // World-aligned wall masks stay fixed when the destructible spans split.
    vec2 maskUV=vec2(vUV.x/(.75*7.),clamp(vWorld.z/2.8,.5/512.,511.5/512.));
    weight=texture(uAlbedo,vec3(maskUV,vBlend.z)).r;

  }
  if((vLayer==TERRAIN&&geometricNormal.z>.95)||(vLayer==VERTICAL_BLEND&&abs(geometricNormal.z)<.5)){
    vec3 otherColor=texture(uAlbedo,vec3(vUV,vBlend.x)).rgb;
    vec3 otherNormal=texture(uNormal,vec3(vUV,vBlend.y)).rgb*2.-1.;
    surfaceColor=mix(surfaceColor,pow(max(otherColor,vec3(0.)),vec3(2.2)),weight);
    otherNormal.xy*=vBlend.w;
    bump=normalize(mix(normalize(bump),normalize(otherNormal),weight));
  }

  if(uNormalEnabled && max(dot(T,T),dot(B,B))>1.e-10) N=normalize(mat3(T*inv,B*inv,N)*bump);
  if(!uModelStyle&&texel.a<.035) discard;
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

auto appendVertex( std::vector<float>& data, glm::vec3 p, glm::vec3 n,
                   glm::vec2 uv ) -> void
{
  data.insert( data.end(), { p.x, p.y, p.z, n.x, n.y, n.z, uv.x, uv.y } );
}

auto boxVertices() -> std::vector<float>
{
  std::vector<float> data;
  constexpr std::array normals{ glm::vec3{ 1, 0, 0 }, glm::vec3{ -1, 0, 0 },
                                glm::vec3{ 0, 1, 0 }, glm::vec3{ 0, -1, 0 },
                                glm::vec3{ 0, 0, 1 }, glm::vec3{ 0, 0, -1 } };
  constexpr std::array corners{ glm::vec2{ 0, 0 }, glm::vec2{ 1, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 1 } };
  for ( const auto& n : normals )
  {
    const auto u = glm::normalize( glm::cross(
        std::abs( n.z ) > .5F ? glm::vec3{ 0, 1, 0 } : glm::vec3{ 0, 0, 1 },
        n ) );
    const auto v = glm::cross( n, u );
    for ( const auto& uv : corners )
    {
      appendVertex( data, n * .5F + u * ( uv.x - .5F ) + v * ( uv.y - .5F ), n,
                    uv );
    }
  }
  return data;
}

auto sphereVertices( int rings = 12, int slices = 16 ) -> std::vector<float>
{
  std::vector<float> data;
  constexpr float pi = std::numbers::pi_v<float>;
  constexpr std::array corners{ glm::vec2{ 0, 0 }, glm::vec2{ 1, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 1 } };
  for ( int j = 0; j < rings; ++j )
  {
    for ( int i = 0; i < slices; ++i )
    {
      for ( const auto& corner : corners )
      {
        const glm::vec2 uv{ ( static_cast<float>( i ) + corner.x ) /
                                static_cast<float>( slices ),
                            ( static_cast<float>( j ) + corner.y ) /
                                static_cast<float>( rings ) };
        const auto theta = uv.x * 2.0F * pi;
        const auto phi = uv.y * pi;
        const glm::vec3 n{ std::sin( phi ) * std::cos( theta ),
                           std::sin( phi ) * std::sin( theta ),
                           std::cos( phi ) };
        appendVertex( data, n * .5F, n, uv );
      }
    }
  }
  return data;
}

constexpr int textureSize = 512;
constexpr int layers = 64;
constexpr GLsizei shadowSize = 2048;
constexpr auto depthSource = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
uniform sampler2DArray uMask;
uniform bool uModelStyle;
uniform vec4 uMaskRegion,uMaskParams;
uniform vec2 uMaskWrap;
in vec2 vUV;
in vec4 vVertexColor;
void main(){
  if(!uModelStyle)return;
  float opacity=vVertexColor.a*uMaskParams.y;
  if(uMaskParams.x>=0.){
    vec2 uv=mix(fract(vUV),clamp(vUV,0.,1.),uMaskWrap);
    if(uMaskRegion.zw==vec2(1.)){
      vec2 inset=.5/vec2(textureSize(uMask,0).xy);
      uv=mix(vUV,clamp(vUV,inset,1.-inset),uMaskWrap);
      opacity*=texture(uMask,vec3(uv,uMaskParams.x)).a;
    }else{
      opacity*=textureLod(uMask,vec3(uMaskRegion.xy+uv*uMaskRegion.zw,uMaskParams.x),0.).a;
    }
  }
  if(opacity<uMaskParams.z)discard;
}
)GLSL";

auto flippedPixels( const Texture& texture ) -> std::vector<std::uint8_t>
{
  std::vector<std::uint8_t> pixels;
  pixels.reserve( texture.pixels.size() );
  const auto row = texture.width * 4U;
  for ( std::size_t y = texture.height; y > 0; --y )
    for ( std::size_t x = 0; x < row; ++x )
      pixels.push_back( texture.pixels.at( ( y - 1U ) * row + x ) );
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

auto quadVertices() -> std::vector<float>
{
  std::vector<float> data;
  constexpr std::array corners{ glm::vec2{ 0, 0 }, glm::vec2{ 1, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 0 },
                                glm::vec2{ 1, 1 }, glm::vec2{ 0, 1 } };
  for ( const auto& uv : corners )
  {
    appendVertex( data, { uv.x - .5F, uv.y - .5F, 0 }, { 0, 0, 1 }, uv );
  }
  return data;
}
}  // namespace

OpenGLRenderer::~OpenGLRenderer() = default;

auto OpenGLRenderer::initializeBatch( Batch& batch,
                                      const std::vector<float>& vertices,
                                      bool vertexColors ) -> void
{
  const auto elements = vertexColors ? 12U : 8U;
  batch.vertexCount = static_cast<GLsizei>( vertices.size() / elements );
  glGenVertexArrays( 1, &batch.vao );
  glGenBuffers( 1, &batch.vertices );
  glGenBuffers( 1, &batch.instances );
  glBindVertexArray( batch.vao );
  glBindBuffer( GL_ARRAY_BUFFER, batch.vertices );
  glBufferData( GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>( vertices.size() * sizeof( float ) ),
                vertices.data(), GL_STATIC_DRAW );
  const auto stride = static_cast<GLsizei>( elements * sizeof( float ) );
  glEnableVertexAttribArray( 0 );
  glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, stride, nullptr );
  glEnableVertexAttribArray( 1 );
  glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, stride,
                         std::bit_cast<const void*>( 3U * sizeof( float ) ) );
  glEnableVertexAttribArray( 2 );
  glVertexAttribPointer( 2, 2, GL_FLOAT, GL_FALSE, stride,
                         std::bit_cast<const void*>( 6U * sizeof( float ) ) );
  if ( vertexColors )
  {
    glEnableVertexAttribArray( 7 );
    glVertexAttribPointer( 7, 4, GL_FLOAT, GL_FALSE, stride,
                           std::bit_cast<const void*>( 8U * sizeof( float ) ) );
  }
  glBindBuffer( GL_ARRAY_BUFFER, batch.instances );
  // Allocate instance storage on demand, rather than reserving 60000 for every
  // model part.
  constexpr std::array offsets{
      offsetof( Instance, position ),
      offsetof( Instance, scale ),
      offsetof( Instance, rotationMaterial ),
      offsetof( Instance, color ),
      offsetof( Instance, world ),
      offsetof( Instance, world ) + sizeof( glm::vec4 ),
      offsetof( Instance, world ) + 2U * sizeof( glm::vec4 ),
      offsetof( Instance, world ) + 3U * sizeof( glm::vec4 ) };
  for ( GLuint i = 0; i < offsets.size(); ++i )
  {
    const auto location = i + ( i < 4U ? 3U : 4U );
    glEnableVertexAttribArray( location );
    glVertexAttribPointer( location, i < 2U ? 3 : 4, GL_FLOAT, GL_FALSE,
                           static_cast<GLsizei>( sizeof( Instance ) ),
                           std::bit_cast<const void*>( offsets[ i ] ) );
    glVertexAttribDivisor( location, 1 );
  }
  glBindVertexArray( 0 );
}

auto OpenGLRenderer::drawBatch( const Batch& batch,
                                const std::vector<Instance>& instances ) -> void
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
    const Mesh3D& source = mesh.geometry;
    auto& part = parts.emplace_back();
    part.material = &mesh.material;
    std::vector<float> vertices;
    vertices.reserve( source.vertices.size() * 12U );
    for ( const auto& vertex : source.vertices )
    {
      vertices.insert( vertices.end(),
                       { vertex.position.x, vertex.position.y,
                         vertex.position.z, vertex.normal.x, vertex.normal.y,
                         vertex.normal.z, vertex.uv.x, vertex.uv.y } );
      const auto color = vertex.color;
      vertices.insert( vertices.end(), { color.r, color.g, color.b, color.a } );
    }
    initializeBatch( part.batch, vertices, true );
    if ( !source.indices.empty() )
    {
      auto& batch = part.batch;
      glBindVertexArray( batch.vao );
      glGenBuffers( 1, &batch.indices );
      glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, batch.indices );
      glBufferData( GL_ELEMENT_ARRAY_BUFFER,
                    static_cast<GLsizeiptr>( source.indices.size() *
                                             sizeof( std::uint32_t ) ),
                    source.indices.data(), GL_STATIC_DRAW );
      batch.indexCount = static_cast<GLsizei>( source.indices.size() );
      glBindVertexArray( 0 );
    }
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

auto OpenGLRenderer::bindTiles() const -> void
{
  for ( const auto unit : { GL_TEXTURE0, GL_TEXTURE1 } )
  {
    glActiveTexture( static_cast<GLenum>( unit ) );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_tiles );
  }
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
  if ( std::cmp_greater( texture->width, limit ) ||
       std::cmp_greater( texture->height, limit ) )
    return {};
  const auto w = static_cast<int>( texture->width );
  const auto h = static_cast<int>( texture->height );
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
auto OpenGLRenderer::prepareSurfaces( const RenderQueue& queue ) -> void
{
  glBindBuffer( GL_UNIFORM_BUFFER, m_styles );
  const auto layer = [ this ]( const TextureRef& ref ) -> float
  {
    if ( !ref ) return -1.F;
    const auto tile = gpuTexture( ref->id );
    return tile.handle != 0 && tile.handle == m_tiles
               ? static_cast<float>( tile.layer )
               : -2.F;
  };
  const auto upload = [ & ]( std::size_t id ) -> void
  {
    if ( id >= m_surfaces.size() || id >= maxStyles || m_uploaded.at( id ) )
      return;
    const auto& mat = m_surfaces.at( id );
    const Binding binding{
        .layers = { layer( mat.albedo ), layer( mat.normalMap ), 0, 0 },
        .mapping = { static_cast<float>( mat.technique ),
                     static_cast<float>( mat.projection ), mat.frequency,
                     static_cast<float>( mat.side ) },
        .uv = mat.uv,
        .lighting = { mat.normalScale, mat.gloss, mat.specular, 0 },
        .blend = { layer( mat.secondary ), layer( mat.secondaryNormal ),
                   layer( mat.mask ), mat.secondaryStrength },
        .colorRegion =
            mat.albedo ? gpuTexture( mat.albedo->id ).region : glm::vec4{},
        .normalRegion = mat.normalMap ? gpuTexture( mat.normalMap->id ).region
                                      : glm::vec4{} };
    if ( std::min( { binding.layers.x, binding.layers.y, binding.blend.x,
                     binding.blend.y, binding.blend.z } ) < -1.F )
    {
      std::cerr << "Failed to upload surface " << id << '\n';
      return;
    }
    glBufferSubData( GL_UNIFORM_BUFFER,
                     static_cast<GLintptr>( id * sizeof( Binding ) ),
                     sizeof( Binding ), &binding );
    m_uploaded.at( id ) = glGetError() == GL_NO_ERROR;
  };
  for ( const auto* items : { &queue.boxes(), &queue.spheres(), &queue.quads(),
                              &queue.transparent(), &queue.particles() } )
  {
    for ( const auto& instance : *items )
    {
      const auto id = static_cast<std::size_t>( instance.rotationMaterial.w );
      if ( id >= m_surfaces.size() || id >= maxStyles )
      {
        std::cerr << "Invalid material " << id << '\n';
        continue;
      }
      upload( id );
      const auto side = m_surfaces.at( id ).side;
      if ( side >= 0 ) upload( static_cast<std::size_t>( side ) );
    }
  }
  for ( std::size_t id = 0; id < queue.visible().models.size(); ++id )
  {
    if ( queue.visible().models.at( id ).empty() || id >= m_resources.size() )
      continue;
    for ( const auto& part : m_resources.at( id )->meshes )
    {
      if ( part.material.albedo ) gpuTexture( part.material.albedo->id );
      if ( part.material.normalMap ) gpuTexture( part.material.normalMap->id );
    }
  }
  bindTiles();
  if ( m_dirty )
  {
    glGenerateMipmap( GL_TEXTURE_2D_ARRAY );
    m_dirty = false;
    std::cout << "GPU uploads: " << m_meshUploads << " meshes, "
              << m_textureUploads << " textures, " << m_texturePages.size()
              << " packed pages\n";
  }
}
auto OpenGLRenderer::bindMaterial( const Material& mat, GLuint& currentColor,
                                   GLuint& currentNormal ) -> bool
{
  const auto color = mat.albedo ? gpuTexture( mat.albedo->id ) : GPUTexture{};
  const auto normal =
      mat.normalMap ? gpuTexture( mat.normalMap->id ) : GPUTexture{};
  if ( ( mat.albedo && !color.handle ) || ( mat.normalMap && !normal.handle ) )
  {
    std::cerr << "Texture upload failed\n";
    return false;
  }
  if ( color.handle && color.handle != currentColor )
  {
    glActiveTexture( GL_TEXTURE0 );
    glBindTexture( GL_TEXTURE_2D_ARRAY, color.handle );
    currentColor = color.handle;
  }
  if ( normal.handle && normal.handle != currentNormal )
  {
    glActiveTexture( GL_TEXTURE1 );
    glBindTexture( GL_TEXTURE_2D_ARRAY, normal.handle );
    currentNormal = normal.handle;
  }
  glUniform4fv( m_modelColorRegion, 1, glm::value_ptr( color.region ) );
  glUniform4fv( m_modelNormalRegion, 1, glm::value_ptr( normal.region ) );
  glUniform4fv( m_modelUV, 1, glm::value_ptr( mat.uv ) );
  glUniform4fv( m_modelBase, 1, glm::value_ptr( mat.baseColor ) );
  glUniform4f( m_modelWrap, mat.clampU ? 1.F : 0.F, mat.clampV ? 1.F : 0.F,
               .5F / textureSize, .5F / textureSize );
  glUniform4f( m_modelLighting, mat.normalScale, mat.gloss, mat.specular, 0 );
  glUniform4f( m_modelLayers,
               color.handle ? static_cast<float>( color.layer ) : -1.F,
               normal.handle ? static_cast<float>( normal.layer ) : -1.F,
               static_cast<float>( mat.alphaMode ), mat.alphaCutoff );
  return true;
}
auto OpenGLRenderer::drawModels( const OpaqueInstances& batches, bool depth )
    -> void
{
  if ( !depth ) glUniform1i( m_modelStyle, 1 );
  GLuint currentColor = m_tiles, currentNormal = m_tiles;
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
      if ( depth && mat.alphaMode == AlphaMode::Mask )
      {
        const auto mask =
            mat.albedo ? gpuTexture( mat.albedo->id ) : GPUTexture{};
        if ( mat.albedo && !mask.handle ) continue;
        glActiveTexture( GL_TEXTURE0 );
        glBindTexture( GL_TEXTURE_2D_ARRAY,
                       mask.handle ? mask.handle : m_tiles );
        glUniform1i( m_maskEnabled, 1 );
        glUniform4fv( m_maskUV, 1, glm::value_ptr( mat.uv ) );
        glUniform4fv( m_maskRegion, 1, glm::value_ptr( mask.region ) );
        glUniform4f( m_maskParams,
                     mask.handle ? static_cast<float>( mask.layer ) : -1.F,
                     mat.baseColor.a, mat.alphaCutoff, 0 );
        glUniform2f( m_maskWrap, mat.clampU ? 1.F : 0.F,
                     mat.clampV ? 1.F : 0.F );
      }
      if ( !depth && !bindMaterial( mat, currentColor, currentNormal ) )
        continue;
      drawBatch( part.batch, instances );
      if ( depth && mat.alphaMode == AlphaMode::Mask )
        glUniform1i( m_maskEnabled, 0 );
    }
  }
  if ( !depth )
  {
    glUniform1i( m_modelStyle, 0 );
    bindTiles();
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
    items.push_back( { .instance = &instance,
                       .part = part,
                       .depth = glm::dot( instance.position, direction ) } );
  };
  for ( const auto& instance : queue.transparent() )
    append( instance, nullptr );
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
  GLuint color = m_tiles, normal = m_tiles;
  std::vector<Instance> run;
  for ( std::size_t start = 0; start < items.size(); )
  {
    const auto* part = items.at( start ).part;
    run.clear();
    do
    {
      run.push_back( *items.at( start++ ).instance );
    } while ( start < items.size() && items.at( start ).part == part );
    if ( part )
    {
      if ( !bindMaterial( *part->material, color, normal ) ) continue;
      glUniform1i( m_modelStyle, 1 );
      drawBatch( part->batch, run );
      glUniform1i( m_modelStyle, 0 );
    }
    else
    {
      bindTiles();
      color = m_tiles;
      normal = m_tiles;
      drawBatch( m_quad, run );
    }
  }
  bindTiles();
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
  glUniform1i( glGetUniformLocation( m_program, "uAlbedo" ), 0 );
  glUniform1i( glGetUniformLocation( m_program, "uNormal" ), 1 );
  m_normalEnabled = glGetUniformLocation( m_program, "uNormalEnabled" );
  m_modelStyle = glGetUniformLocation( m_program, "uModelStyle" );
  m_modelUV = glGetUniformLocation( m_program, "uModelUV" );
  m_modelBase = glGetUniformLocation( m_program, "uModelBase" );
  m_modelWrap = glGetUniformLocation( m_program, "uModelWrap" );
  m_modelLighting = glGetUniformLocation( m_program, "uModelLighting" );
  m_modelLayers = glGetUniformLocation( m_program, "uModelLayers" );
  glGenBuffers( 1, &m_styles );
  glBindBuffer( GL_UNIFORM_BUFFER, m_styles );
  glBufferData( GL_UNIFORM_BUFFER,
                static_cast<GLsizeiptr>( maxStyles * sizeof( Binding ) ),
                nullptr, GL_DYNAMIC_DRAW );
  glBindBufferBase( GL_UNIFORM_BUFFER, 0, m_styles );
  glUniformBlockBinding( m_program,
                         glGetUniformBlockIndex( m_program, "Styles" ), 0 );
  m_modelColorRegion = glGetUniformLocation( m_program, "uModelColorRegion" );
  m_modelNormalRegion = glGetUniformLocation( m_program, "uModelNormalRegion" );

  initializeBatch( m_box, boxVertices() );
  initializeBatch( m_sphere, sphereVertices() );
  initializeBatch( m_quad, quadVertices() );
  initializeBatch( m_particle, sphereVertices( 4, 6 ) );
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
  m_maskEnabled = glGetUniformLocation( m_depthProgram, "uModelStyle" );
  m_maskUV = glGetUniformLocation( m_depthProgram, "uModelUV" );
  m_maskRegion = glGetUniformLocation( m_depthProgram, "uMaskRegion" );
  m_maskParams = glGetUniformLocation( m_depthProgram, "uMaskParams" );
  m_maskWrap = glGetUniformLocation( m_depthProgram, "uMaskWrap" );
  m_depthMatrix = glGetUniformLocation( m_depthProgram, "uViewProjection" );
  m_lightMatrix = glGetUniformLocation( m_program, "uLightMatrix" );
  glUniform1i( glGetUniformLocation( m_program, "uShadow" ), 2 );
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
  prepareSurfaces( renderQueue );
  glUseProgram( m_depthProgram );
  glUniformMatrix4fv( m_depthMatrix, 1, GL_FALSE,
                      glm::value_ptr( lightMatrix ) );
  glEnable( GL_POLYGON_OFFSET_FILL );
  glPolygonOffset( 1.5F, 2.0F );
  drawBatch( m_box, renderQueue.boxes() );
  drawBatch( m_sphere, renderQueue.spheres() );
  drawModels( renderQueue.visible(), true );
  const auto& casters = renderQueue.shadowCasters();
  drawBatch( m_box, casters.boxes );
  drawBatch( m_sphere, casters.spheres );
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

  drawBatch( m_box, renderQueue.boxes() );
  drawBatch( m_sphere, renderQueue.spheres() );
  drawModels( renderQueue.visible(), false );
  drawBatch( m_particle, renderQueue.particles() );
  glEnable( GL_BLEND );
  glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
  glDepthMask( GL_FALSE );
  drawBatch( m_quad, renderQueue.quads() );
  drawTransparent( renderQueue, glm::normalize( eye - center ) );
  glDepthMask( GL_TRUE );
  glDisable( GL_BLEND );
  glBindVertexArray( 0 );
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
  m_uploaded = {};
  glDeleteTextures( 1, &m_tiles );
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
