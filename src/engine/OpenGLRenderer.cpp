#include "engine/OpenGLRenderer.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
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

#include "engine/Camera3D.h"
#include "engine/Mesh3D.h"
#include "engine/Model3D.h"
#include "engine/PrimitiveMesh.h"
#include "engine/RenderQueue.h"
#include "engine/opengl/TextureAtlas.h"

extern "C" auto beginPerformanceGpu( int pass ) -> void;
extern "C" auto endPerformanceGpu() -> void;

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
layout(location=6) in vec4 iInstanceColor;
layout(location=7) in vec4 aVertexColor;
layout(location=12) in uint iStyle;
layout(location=13) in uvec4 aJoints;
layout(location=14) in vec4 aWeights;
uniform highp sampler2D uJointPalette;
uniform bool uSkinned;
mat4 jointMatrix(uint joint){
  int row=int(joint);
  return mat4(texelFetch(uJointPalette,ivec2(0,row),0),
              texelFetch(uJointPalette,ivec2(1,row),0),
              texelFetch(uJointPalette,ivec2(2,row),0),
              texelFetch(uJointPalette,ivec2(3,row),0));
}
flat out highp uvec2 vMaterial;
// Resolve the common material payload per vertex, not per fragment.
flat out vec4 vLayer0,vLighting,vLayer1,vColorRegion0,vColor,vWrap;
uniform mat4 uViewProjection;
// One RGBA32F texel per material field; integer addressing, no filtering.
uniform highp sampler2D uMaterialTable;
vec4 materialField(uint row,int field){
  return texelFetch(uMaterialTable,ivec2(field,int(row)),0);
}
uniform mat4 uLightMatrix;
out vec4 vShadow;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec4 vLayerUV;
out vec4 vVertexColor;
flat out vec4 vInstanceColor;
vec2 mappedUV(float projection,float rate,vec4 transform){
  vec2 uv=aUV*rate;
  if(projection==1.){
    vec3 n=abs(vNormal);
    uv=(n.z>.5?vWorld.xy:(n.x>.5?vWorld.yz:vWorld.xz))*rate;
  }else if(projection==2.)uv=abs(vNormal.z)>.95?vWorld.xy*rate:aUV;
  else if(projection==3.){
    vec3 n=abs(aNormal);
    vec2 span=n.z>.5?iScale.xy:(n.x>.5?iScale.yz:iScale.xz);
    uv=aUV*max(span*rate,vec2(1.));
  }
  return transform.xy+uv*transform.zw;
}
void main(){
  vec3 c=cos(iRotation),s=sin(iRotation);
  mat3 rz=mat3(c.x,s.x,0.,-s.x,c.x,0.,0.,0.,1.);
  mat3 ry=mat3(c.y,0.,-s.y,0.,1.,0.,s.y,0.,c.y);
  mat3 rx=mat3(1.,0.,0.,0.,c.z,s.z,0.,-s.z,c.z);
  mat3 r=rz*ry*rx;
  vec3 position=aPosition,normal=aNormal;
  if(uSkinned){
    mat4 skin=aWeights.x*jointMatrix(aJoints.x)+aWeights.y*jointMatrix(aJoints.y)
             +aWeights.z*jointMatrix(aJoints.z)+aWeights.w*jointMatrix(aJoints.w);
    position=(skin*vec4(position,1.)).xyz;
    normal=normalize(mat3(skin)*normal);
  }
  vWorld=iPosition+r*(position*iScale);
  vNormal=normalize(r*(normal/max(iScale,vec3(.001))));
  if(iWorld[3].w==1.){
    vWorld=(iWorld*vec4(position,1.)).xyz;
    vNormal=normalize(transpose(inverse(mat3(iWorld)))*normal);
  }
  vUV=aUV;
  vVertexColor=aVertexColor;
  uint row=iStyle;
  vec4 mapping=materialField(row,1);
  uint side=0u;
  if(mapping.w>.5&&aNormal.z<.5){
    side=1u;
    row+=1u;
    mapping=materialField(row,1);
  }
  vMaterial=uvec2(row,side);
  vLayer0=materialField(row,0);
  vLighting=vec4(materialField(row,3).xyz,mapping.x);
  vLayer1=materialField(row,4);
  vColorRegion0=materialField(row,5);
  vColor=materialField(row,7);
  vWrap=materialField(row,8);
  vUV=mappedUV(mapping.y,mapping.z,materialField(row,2));
  vec4 nextMapping=materialField(row,14);
  vec4 maskMapping=materialField(row,16);
  vLayerUV=vec4(mappedUV(nextMapping.x,nextMapping.y,materialField(row,15)),
                mappedUV(maskMapping.x,maskMapping.y,materialField(row,12)));
  vInstanceColor=iInstanceColor;
  vShadow=uLightMatrix*vec4(vWorld,1.);
  gl_Position=uViewProjection*vec4(vWorld,1.);
})GLSL";
constexpr auto fragmentSource = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in vec4 vLayerUV;
in vec4 vVertexColor;
flat in vec4 vInstanceColor;
flat in highp uvec2 vMaterial;
flat in vec4 vLayer0,vLighting,vLayer1,vColorRegion0,vColor,vWrap;
uniform sampler2DArray uColorTexture0,uNormalTexture0,uColorTexture1,uNormalTexture1,uMaskTexture1;
uniform sampler2DArray uSideColorTexture0,uSideNormalTexture0,uSideColorTexture1,uSideNormalTexture1,uSideMaskTexture1;
uniform bool uNormalEnabled;
// One RGBA32F texel per material field; integer addressing, no filtering.
uniform highp sampler2D uMaterialTable;
vec4 materialField(uint row,int field){
  return texelFetch(uMaterialTable,ivec2(field,int(row)),0);
}
const float TERRAIN=1.,VERTICAL_BLEND=2.,FLAME=3.,SMOKE=4.,GLASS=5.,STAIN=6.;
vec4 sampleImage(highp sampler2DArray images,vec4 region,float layer,vec2 uv,vec2 wrapMode){
  if(region.z==1.&&region.w==1.){
    vec2 inset=.5/vec2(textureSize(images,0).xy);
    return texture(images,vec3(mix(uv,clamp(uv,inset,1.-inset),wrapMode),layer));
  }
  vec2 logical=mix(fract(uv),clamp(uv,0.,1.),wrapMode);
  return textureLod(images,vec3(region.xy+logical*region.zw,layer),0.);
}
vec4 samplePair(highp sampler2DArray faceImage,highp sampler2DArray sideImage,
                vec4 region,float layer,vec2 uv,vec2 wrapMode){
  if(vMaterial.y==0u)return sampleImage(faceImage,region,layer,uv,wrapMode);
  return sampleImage(sideImage,region,layer,uv,wrapMode);
}
uniform sampler2D uShadow;
in vec4 vShadow;
uniform vec3 uCamera;
uniform vec3 uCameraTarget;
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
vec3 mappedNormal(vec3 N,vec3 direction,vec2 uv){
  vec3 dp1=dFdx(vWorld),dp2=dFdy(vWorld);
  vec2 du1=dFdx(uv),du2=dFdy(uv);
  vec3 T=cross(dp2,N)*du1.x+cross(N,dp1)*du2.x;
  vec3 B=cross(dp2,N)*du1.y+cross(N,dp1)*du2.y;
  float magnitude=max(dot(T,T),dot(B,B));
  if(!uNormalEnabled||magnitude<=1.e-10)return N;
  float inv=inversesqrt(magnitude);
  return normalize(mat3(T*inv,B*inv,N)*direction);
}
void main(){
  float vLayer=vLighting.w;
  if(vLayer==FLAME){
    vec2 p=vec2(vUV.x*2.-1.,vUV.y);
    float t=vInstanceColor.a;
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
    float opacity=(1.-smoothstep(.15,1.,r))*detail*vInstanceColor.a;
    if(opacity<.012) discard;
    outColor=vec4(vInstanceColor.rgb,opacity);
    return;
  }
  if(vLayer==GLASS){
    float edge=1.-smoothstep(.005,.04,min(min(vUV.x,1.-vUV.x),min(vUV.y,1.-vUV.y)));
    float streak=1.-smoothstep(.01,.06,abs(vUV.x+vUV.y*.23-.62));
    outColor=vec4(mix(vInstanceColor.rgb,vec3(.8,.94,1.),max(edge,streak*.4)),vInstanceColor.a+edge*.25);
    return;
  }
  vec3 geometricNormal=normalize(vNormal);
  vec4 texel=vLayer0.x<0.?vec4(1.):samplePair(uColorTexture0,uSideColorTexture0,vColorRegion0,vLayer0.x,vUV,vWrap.xy);
  vec3 direction0=vLayer0.y<0.?vec3(0.,0.,1.):samplePair(uNormalTexture0,uSideNormalTexture0,materialField(vMaterial.x,6),vLayer0.y,vUV,vWrap.xy).rgb*2.-1.;
  direction0.xy*=vLighting.x;
  vec3 N=mappedNormal(geometricNormal,direction0,vUV);
  vec3 surfaceColor=pow(max(texel.rgb,vec3(0.)),vec3(2.2));
  // Layer zero defines coverage, including in the shadow pass.
  texel.a*=vVertexColor.a*vColor.a;
  if(vLayer0.z==0.)texel.a=1.;
  if(vLayer0.z==1.&&texel.a<vLayer0.w)discard;
  if(vWrap.z>1.5){
    vec2 layerUV=vLayerUV.xy;
    vec2 maskUV=vLayerUV.zw;
    vec2 layerWrap=materialField(vMaterial.x,14).zw;
    vec2 maskWrap=materialField(vMaterial.x,16).zw;
    float weight=vLayer1.z<0.?1.:samplePair(uMaskTexture1,uSideMaskTexture1,materialField(vMaterial.x,11),vLayer1.z,maskUV,maskWrap).r;
    if(vLayer==TERRAIN){
      if(geometricNormal.z>.95){
        vec2 fade=materialField(vMaterial.x,13).xy;
        vec2 world=vWorld.xy;
        float outer=smoothstep(fade.x,fade.y,max(abs(world.x),abs(world.y)));
        vec2 tracks=abs(world+1.5*sin(world.yx*.14));
        float edge=.26*sin(world.x*3.1)*cos(world.y*2.7);
        float path=1.-smoothstep(1.1,2.4,min(tracks.x,tracks.y)+edge);
        weight=mix(weight,path*.83,outer);
      }else weight=0.;
    }else if(vLayer==VERTICAL_BLEND&&abs(geometricNormal.z)>=.5)weight=0.;
    weight=clamp(weight*vWrap.w,0.,1.);
    vec3 layerColor=vLayer1.x<0.?vec3(1.):samplePair(uColorTexture1,uSideColorTexture1,materialField(vMaterial.x,9),vLayer1.x,layerUV,layerWrap).rgb;
    vec3 direction1=vLayer1.y<0.?vec3(0.,0.,1.):samplePair(uNormalTexture1,uSideNormalTexture1,materialField(vMaterial.x,10),vLayer1.y,layerUV,layerWrap).rgb*2.-1.;
    direction1.xy*=vLayer1.w;
    vec3 nextNormal=mappedNormal(geometricNormal,direction1,layerUV);
    surfaceColor=mix(surfaceColor,pow(max(layerColor,vec3(0.)),vec3(2.2)),weight);
    N=normalize(mix(N,nextNormal,weight));
  }
  surfaceColor*=vVertexColor.rgb*vColor.rgb;
  vec3 base=surfaceColor*pow(max(vInstanceColor.rgb,vec3(0.)),vec3(2.2));
  vec3 viewDir=normalize(uCamera-vWorld);
  vec3 key=normalize(vec3(-.6,-.4,1.));
  float shadow=visibility(geometricNormal,key);
  vec3 lit=base*(uAmbient+vec3(.68,.72,.83)*max(dot(N,key),0.)*shadow);
  float keyLightSpecularStrength=vLighting.y;
  lit+=vec3(keyLightSpecularStrength)*pow(max(dot(N,normalize(key+viewDir)),0.),24.)*shadow;
  for(int i=0;i<uLightCount;i++){
    vec3 d=uLightPositions[i].xyz-vWorld;
    float radius=max(uLightPositions[i].w,.01);
    float distanceSquared=dot(d,d);
    // Outside the radius the original attenuation is exactly zero.
    if(distanceSquared>=radius*radius)continue;
    float dist=sqrt(distanceSquared);
    float a=max(0.,1.-dist/radius);
    vec3 L=d/max(dist,.001);
    float diffuse=max(dot(N,L),0.);
    float spec=pow(max(dot(N,normalize(L+viewDir)),0.),20.);
    lit+=(base*diffuse+spec*vLighting.z)*uLightColors[i].rgb*uLightColors[i].w*a*a;
  }
  lit+=vInstanceColor.rgb*vInstanceColor.a;
  float fog=smoothstep(12.,23.,distance(vWorld.xy,uCameraTarget.xy));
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

constexpr GLsizei shadowSize = 2048;
constexpr auto depthSource = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
uniform sampler2DArray uColorTexture0,uSideColorTexture0;
uniform bool uMaskEnabled;
in vec2 vUV;
in vec4 vVertexColor;
flat in highp uvec2 vMaterial;
flat in vec4 vLayer0,vColorRegion0,vColor,vWrap;
float opacityAt(highp sampler2DArray image){
  vec4 region=vColorRegion0;
  if(region.z==1.&&region.w==1.){
    vec2 inset=.5/vec2(textureSize(image,0).xy);
    vec2 uv=mix(vUV,clamp(vUV,inset,1.-inset),vWrap.xy);
    return texture(image,vec3(uv,vLayer0.x)).a;
  }
  vec2 uv=mix(fract(vUV),clamp(vUV,0.,1.),vWrap.xy);
  return textureLod(image,vec3(region.xy+uv*region.zw,vLayer0.x),0.).a;
}
void main(){
  if(!uMaskEnabled)return;
  float opacity=vVertexColor.a*vColor.a;
  if(vLayer0.x>=0.)
    opacity*=(vMaterial.y==0u?opacityAt(uColorTexture0):opacityAt(uSideColorTexture0));
  if(opacity<vLayer0.w)discard;
}
)GLSL";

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
  if ( !geometry.skinWeights.empty() )
  {
    glGenBuffers( 1, &batch.skin );
    glBindBuffer( GL_ARRAY_BUFFER, batch.skin );
    glBufferData( GL_ARRAY_BUFFER,
                  static_cast<GLsizeiptr>( geometry.skinWeights.size() * sizeof( SkinWeights ) ),
                  geometry.skinWeights.data(), GL_STATIC_DRAW );
    const auto skinStride = static_cast<GLsizei>( sizeof( SkinWeights ) );
    glEnableVertexAttribArray( 13 );
    glVertexAttribIPointer( 13, 4, GL_UNSIGNED_INT, skinStride,
                           std::bit_cast<const void*>( offsetof( SkinWeights, joints ) ) );
    glEnableVertexAttribArray( 14 );
    glVertexAttribPointer( 14, 4, GL_FLOAT, GL_FALSE, skinStride,
                          std::bit_cast<const void*>( offsetof( SkinWeights, weights ) ) );
  }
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
      offsetof( DrawInstance, position ),
      offsetof( DrawInstance, scale ),
      offsetof( DrawInstance, rotation ),
      offsetof( DrawInstance, color ),
      offsetof( DrawInstance, world ),
      offsetof( DrawInstance, world ) + sizeof( glm::vec4 ),
      offsetof( DrawInstance, world ) + 2U * sizeof( glm::vec4 ),
      offsetof( DrawInstance, world ) + 3U * sizeof( glm::vec4 ) };
  for ( GLuint i = 0; i < offsets.size(); ++i )
  {
    const auto location = i + ( i < 4U ? 3U : 4U );
    glEnableVertexAttribArray( location );
    glVertexAttribPointer( location, i < 3U ? 3 : 4, GL_FLOAT, GL_FALSE,
                           static_cast<GLsizei>( sizeof( DrawInstance ) ),
                           std::bit_cast<const void*>( offsets[ i ] ) );
    glVertexAttribDivisor( location, 1 );
  }
  glEnableVertexAttribArray( 12 );
  glVertexAttribIPointer( 12, 1, GL_UNSIGNED_INT,
                          static_cast<GLsizei>( sizeof( DrawInstance ) ),
                          std::bit_cast<const void*>( offsetof( DrawInstance, styleIndex ) ) );
  glVertexAttribDivisor( 12, 1 );
  glBindVertexArray( 0 );
}

auto OpenGLRenderer::drawBatch( const Batch& batch,
                                std::span<const DrawInstance> instances ) -> void
{
  if ( instances.empty() )
  {
    return;
  }
  const auto count = instances.size();
  if ( count >
       static_cast<std::size_t>( std::numeric_limits<GLsizeiptr>::max() ) /
           sizeof( DrawInstance ) )
  {
    std::cerr << "Instance buffer exceeds GL address space\n";
    return;
  }
  glBindVertexArray( batch.vao );
  glBindBuffer( GL_ARRAY_BUFFER, batch.instances );
  if ( count > batch.instanceCapacity )
  {
    glBufferData( GL_ARRAY_BUFFER,
                  static_cast<GLsizeiptr>( count * sizeof( DrawInstance ) ),
                  instances.data(), GL_STREAM_DRAW );
    batch.instanceCapacity = count;
  }
  else
  {
    glBufferSubData( GL_ARRAY_BUFFER, 0,
                     static_cast<GLsizeiptr>( count * sizeof( DrawInstance ) ),
                     instances.data() );
  }
  ++m_stats.drawCalls;
  const auto elements = batch.indexCount > 0 ? batch.indexCount : batch.vertexCount;
  m_stats.triangles += static_cast<std::size_t>( elements / 3 ) * count;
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
      glDeleteBuffers( 1, &part.batch.skin );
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

auto OpenGLRenderer::resolveMaterial( const Material& material )
    -> std::optional<MaterialBinding>
{
  if ( material.layers.empty() || material.layers.size() > 2U )
  {
    std::cerr << "OpenGL supports one or two material layers; received "
              << material.layers.size() << '\n';
    return {};
  }
  const auto& first = material.layers.front();
  const MaterialLayer empty;
  const auto& next = material.layers.size() == 2U ? material.layers.at( 1 ) : empty;
  const std::array references{ first.colorTexture, first.normalTexture,
                               next.colorTexture, next.normalTexture,
                               next.blendMaskTexture };
  std::array<TextureAtlas::Region, 5> textures{};
  for ( std::size_t i = 0; i < references.size(); ++i )
  {
    if ( !references.at( i ) ) continue;
    textures.at( i ) = m_textureAtlas.resolve( references.at( i )->id() );
    if ( !textures.at( i ).handle ) return {};
  }
  const auto layer = [ & ]( std::size_t i ) -> float
  {
    const auto& texture = textures.at( i );
    return texture.handle ? static_cast<float>( texture.layer ) : -1.F;
  };
  const auto mapping = []( const TextureMapping& map ) -> glm::vec4
  {
    return { static_cast<float>( map.projection ), map.frequency,
             map.clampU ? 1.F : 0.F, map.clampV ? 1.F : 0.F };
  };
  return MaterialBinding{
      .style = { .layer0 = { layer( 0 ), layer( 1 ),
                              static_cast<float>( material.alphaMode ), material.alphaCutoff },
                 .mapping0 = { static_cast<float>( material.renderTechnique ),
                               static_cast<float>( first.textureMapping.projection ),
                               first.textureMapping.frequency,
                               material.sideMaterialId ? 1.F : 0.F },
                 .transform0 = first.textureMapping.uvTransform,
                 .lighting = { first.normalScale, material.keyLightSpecularStrength,
                               material.pointLightSpecularStrength, 0.F },
                 .layer1 = { layer( 2 ), layer( 3 ), layer( 4 ), next.normalScale },
                 .colorRegion0 = textures.at( 0 ).region,
                 .normalRegion0 = textures.at( 1 ).region,
                 .color = material.color,
                 .wrap0 = { first.textureMapping.clampU ? 1.F : 0.F,
                            first.textureMapping.clampV ? 1.F : 0.F,
                            static_cast<float>( material.layers.size() ), next.blendWeight },
                 .colorRegion1 = textures.at( 2 ).region,
                 .normalRegion1 = textures.at( 3 ).region,
                 .maskRegion1 = textures.at( 4 ).region,
                 .maskTransform1 = next.blendMaskMapping.uvTransform,
                 .terrainFade = { material.terrainBlendFade, 0.F, 0.F },
                 .mapping1 = mapping( next.textureMapping ),
                 .transform1 = next.textureMapping.uvTransform,
                 .maskMapping1 = mapping( next.blendMaskMapping ) },
      .textures = textures };
}

auto OpenGLRenderer::materialSlot( const Material& material )
    -> std::optional<MaterialSlot>
{
  // CPU resources are immutable after game asset loading and outlive the backend.
  if ( const auto found = m_materialSlots.find( &material ); found != m_materialSlots.end() )
    return found->second;
  const auto face = resolveMaterial( material );
  if ( !face ) return {};
  std::optional<MaterialBinding> side;
  if ( material.sideMaterialId )
  {
    if ( *material.sideMaterialId >= m_surfaces.size() ) return {};
    side = resolveMaterial( m_surfaces.at( *material.sideMaterialId ) );
    if ( !side ) return {};
  }
  std::array<GLuint, 10> handles{};
  for ( std::size_t i = 0; i < face->textures.size(); ++i )
  {
    handles.at( i ) = face->textures.at( i ).handle;
    if ( side ) handles.at( i + 5U ) = side->textures.at( i ).handle;
  }
  // An absent texture does not constrain that sampler. Materials using
  // different regions/layers of the same actual GPU array are compatible.
  std::size_t groupIndex = 0;
  for ( ; groupIndex < m_materialGroups.size(); ++groupIndex )
  {
    const auto& group = m_materialGroups.at( groupIndex );
    if ( group.used + 2U > stylesPerGroup ) continue;
    bool compatible = true;
    for ( std::size_t i = 0; i < handles.size(); ++i )
      if ( handles.at( i ) && group.handles.at( i ) &&
           handles.at( i ) != group.handles.at( i ) ) compatible = false;
    if ( compatible ) break;
  }
  if ( groupIndex == m_materialGroups.size() )
  {
    MaterialGroup group;
    group.table = createMaterialTable();
    if ( !group.table ) return {};
    m_materialGroups.push_back( group );
  }
  auto& group = m_materialGroups.at( groupIndex );
  const std::array styles{ face->style, side ? side->style : Binding{} };
  bindMaterialTable( group.table );
  glTexSubImage2D( GL_TEXTURE_2D, 0, 0, static_cast<GLint>( group.used ),
                   styleFields, static_cast<GLsizei>( styles.size() ),
                   GL_RGBA, GL_FLOAT, styles.data() );
  if ( glGetError() != GL_NO_ERROR ) return {};
  for ( std::size_t i = 0; i < handles.size(); ++i )
    if ( handles.at( i ) ) group.handles.at( i ) = handles.at( i );
  const MaterialSlot slot{ .group = groupIndex,
                           .styleIndex = static_cast<std::uint32_t>( group.used ) };
  group.used += styles.size();
  m_materialSlots.emplace( &material, slot );
  return slot;
}

auto OpenGLRenderer::surfaceSlot( MaterialID id ) -> std::optional<MaterialSlot>
{
  if ( id >= m_surfaces.size() )
  {
    std::cerr << "Unknown material " << id << '\n';
    return {};
  }
  return materialSlot( m_surfaces.at( id ) );
}

auto OpenGLRenderer::bindMaterialTable( GLuint table ) -> void
{
  // Uploads need the active unit even when the binding is unchanged.
  glActiveTexture( GL_TEXTURE11 );
  if ( m_boundMaterialTable == table ) return;
  glBindTexture( GL_TEXTURE_2D, table );
  m_boundMaterialTable = table;
}

auto OpenGLRenderer::createMaterialTable() -> GLuint
{
  GLuint table{};
  glGenTextures( 1, &table );
  bindMaterialTable( table );
  glTexStorage2D( GL_TEXTURE_2D, 1, GL_RGBA32F, styleFields,
                  static_cast<GLsizei>( stylesPerGroup ) );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
  if ( glGetError() == GL_NO_ERROR ) return table;
  glDeleteTextures( 1, &table );
  m_boundMaterialTable = 0;
  return 0;
}

auto OpenGLRenderer::bindGroup( std::size_t index ) -> void
{
  // Resolve-on-demand may have uploaded a new complete array layer.
  m_textureAtlas.generateMipmaps();
  const auto& group = m_materialGroups.at( index );
  if ( m_boundMaterialTable != group.table ) bindMaterialTable( group.table );
  constexpr std::array<GLenum, 10> units{ GL_TEXTURE0, GL_TEXTURE1, GL_TEXTURE3,
      GL_TEXTURE4, GL_TEXTURE5, GL_TEXTURE6, GL_TEXTURE7, GL_TEXTURE8,
      GL_TEXTURE9, GL_TEXTURE10 };
  for ( std::size_t i = 0; i < units.size(); ++i )
    m_textureAtlas.bind( units.at( i ), group.handles.at( i ) );
}

auto OpenGLRenderer::appendInstance( std::vector<DrawInstance>& destination,
                                     const Instance& instance, std::uint32_t style ) -> void
{
  destination.push_back( { .position = instance.position,
                           .scale = instance.scale,
                           .rotation = instance.rotation,
                           .styleIndex = style,
                           .color = instance.color,
                           .world = instance.world } );
}

auto OpenGLRenderer::drawInstances( const Batch& batch,
                                    std::span<const Instance> instances,
                                    std::uint32_t style ) -> void
{
  m_drawInstances.clear();
  m_drawInstances.reserve( instances.size() );
  for ( const auto& instance : instances ) appendInstance( m_drawInstances, instance, style );
  drawBatch( batch, m_drawInstances );
}

auto OpenGLRenderer::prepareTextures( const RenderQueue& queue ) -> void
{
  // Prepare immutable style slots only on first use, before any draw.
  const auto prepare = [ this ]( const Material& material ) -> void
  {
    static_cast<void>( materialSlot( material ) );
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
  m_textureAtlas.generateMipmaps();
}

auto OpenGLRenderer::drawPrimitiveBatches( const Batch& batch,
                                            const PrimitiveBatches& groups,
                                            bool depth ) -> void
{
  if ( depth )
  {
    // The existing primitive shadow path is solid, independent of material.
    // Keep a single draw for each geometry rather than a draw per material.
    m_drawInstances.clear();
    for ( const auto& entry : groups )
      for ( const auto& instance : entry.second ) appendInstance( m_drawInstances, instance, 0 );
    drawBatch( batch, m_drawInstances );
    return;
  }
  m_primitiveRuns.resize( m_materialGroups.size() );
  for ( auto& run : m_primitiveRuns ) run.clear();
  for ( const auto& entry : groups )
  {
    if ( entry.second.empty() ) continue;
    const auto slot = surfaceSlot( entry.first );
    if ( !slot ) continue;
    if ( m_primitiveRuns.size() < m_materialGroups.size() )
      m_primitiveRuns.resize( m_materialGroups.size() );
    auto& run = m_primitiveRuns.at( slot->group );
    for ( const auto& instance : entry.second ) appendInstance( run, instance, slot->styleIndex );
  }
  for ( std::size_t i = 0; i < m_primitiveRuns.size(); ++i )
  {
    if ( m_primitiveRuns.at( i ).empty() ) continue;
    bindGroup( i );
    drawBatch( batch, m_primitiveRuns.at( i ) );
  }
}

auto OpenGLRenderer::drawOrderedPrimitives( const Batch& batch,
                                             std::span<const Instance> instances ) -> void
{
  // Preserve order; only merge adjacent draws sharing compatible GPU resources.
  m_drawInstances.clear();
  std::optional<std::size_t> group;
  const auto flush = [ & ]() -> void
  {
    if ( !group || m_drawInstances.empty() ) return;
    bindGroup( *group );
    drawBatch( batch, m_drawInstances );
    m_drawInstances.clear();
  };
  for ( const auto& instance : instances )
  {
    const auto slot = surfaceSlot( instance.material );
    if ( !slot ) continue;
    if ( group != slot->group )
    {
      flush();
      group = slot->group;
    }
    appendInstance( m_drawInstances, instance, slot->styleIndex );
  }
  flush();
}

auto OpenGLRenderer::drawModels( const OpaqueInstances& batches, bool depth,
                                 const std::vector<glm::mat4>*& uploadedPose ) -> void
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
      std::uint32_t style = 0;
      if ( !depth || mask )
      {
        const auto slot = materialSlot( mat );
        if ( !slot ) continue;
        bindGroup( slot->group );
        style = slot->styleIndex;
      }
      if ( mask ) glUniform1i( m_maskEnabled, 1 );
      if ( part.batch.skin )
      {
        const auto enabled = depth ? m_depthSkinEnabled : m_skinEnabled;
        glUniform1i( enabled, 1 );
        glActiveTexture( GL_TEXTURE12 );
        glBindTexture( GL_TEXTURE_2D, m_jointTexture );
        static_assert( sizeof( glm::mat4 ) == 16U * sizeof( float ) );
        for ( const auto& instance : instances )
        {
          if ( !instance.skinPose || instance.skinPose->empty() ||
               instance.skinPose->size() > 256U ) continue;
          // An immutable frame pose can serve multiple mesh parts and passes.
          if ( uploadedPose != instance.skinPose.get() )
          {
            glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, 4,
                             static_cast<GLsizei>( instance.skinPose->size() ),
                             GL_RGBA, GL_FLOAT, glm::value_ptr( instance.skinPose->front() ) );
            uploadedPose = instance.skinPose.get();
          }
          drawInstances( part.batch, std::span<const Instance>{ &instance, 1U }, style );
        }
        glUniform1i( enabled, 0 );
      }
      else
        drawInstances( part.batch, instances, style );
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
  // Preserve the sorted sequence, batching adjacent compatible geometry.
  m_drawInstances.clear();
  const Batch* batch = nullptr;
  std::optional<std::size_t> group;
  const auto flush = [ & ]() -> void
  {
    if ( !batch || !group || m_drawInstances.empty() ) return;
    bindGroup( *group );
    drawBatch( *batch, m_drawInstances );
    m_drawInstances.clear();
  };
  for ( const auto& item : items )
  {
    const auto slot = item.part ? materialSlot( *item.part->material )
                                : surfaceSlot( item.instance->material );
    if ( !slot ) continue;
    const auto* nextBatch = item.part ? &item.part->batch : &m_quad;
    if ( batch != nextBatch || group != slot->group )
    {
      flush();
      batch = nextBatch;
      group = slot->group;
    }
    appendInstance( m_drawInstances, *item.instance, slot->styleIndex );
  }
  flush();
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
  m_cameraTarget = glGetUniformLocation( m_program, "uCameraTarget" );
  m_lightPositions = glGetUniformLocation( m_program, "uLightPositions[0]" );
  m_lightColors = glGetUniformLocation( m_program, "uLightColors[0]" );
  m_lightCount = glGetUniformLocation( m_program, "uLightCount" );
  m_ambient = glGetUniformLocation( m_program, "uAmbient" );
  constexpr std::array samplerNames{ "uColorTexture0", "uNormalTexture0", "uShadow",
      "uColorTexture1", "uNormalTexture1", "uMaskTexture1", "uSideColorTexture0",
      "uSideNormalTexture0", "uSideColorTexture1", "uSideNormalTexture1", "uSideMaskTexture1" };
  for ( std::size_t unit = 0; unit < samplerNames.size(); ++unit )
    glUniform1i( glGetUniformLocation( m_program, samplerNames.at( unit ) ),
                 static_cast<GLint>( unit ) );
  m_textureAtlas.initialize();
  m_normalEnabled = glGetUniformLocation( m_program, "uNormalEnabled" );
  glUniform1i( glGetUniformLocation( m_program, "uMaterialTable" ), 11 );
  m_skinEnabled = glGetUniformLocation( m_program, "uSkinned" );
  glUniform1i( m_skinEnabled, 0 );
  glUniform1i( glGetUniformLocation( m_program, "uJointPalette" ), 12 );
  m_defaultMaterialTable = createMaterialTable();
  if ( !m_defaultMaterialTable ) return false;
  const std::array<Binding, stylesPerGroup> initialStyles{};
  glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, styleFields,
                   static_cast<GLsizei>( stylesPerGroup ), GL_RGBA, GL_FLOAT,
                   initialStyles.data() );
  if ( glGetError() != GL_NO_ERROR ) return false;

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
  glUseProgram( m_depthProgram );
  glUniform1i( glGetUniformLocation( m_depthProgram, "uMaterialTable" ), 11 );
  m_depthSkinEnabled = glGetUniformLocation( m_depthProgram, "uSkinned" );
  glUniform1i( m_depthSkinEnabled, 0 );
  glUniform1i( glGetUniformLocation( m_depthProgram, "uJointPalette" ), 12 );
  // Disabled integer attributes on static VAOs still require an integer default.
  glVertexAttribI4ui( 13, 0U, 0U, 0U, 0U );
  glGenTextures( 1, &m_jointTexture );
  glActiveTexture( GL_TEXTURE12 );
  glBindTexture( GL_TEXTURE_2D, m_jointTexture );
  glTexStorage2D( GL_TEXTURE_2D, 1, GL_RGBA32F, 4, 256 );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
  glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
  m_maskEnabled = glGetUniformLocation( m_depthProgram, "uMaskEnabled" );
  glUniform1i( m_maskEnabled, 0 );
  glUniform1i( glGetUniformLocation( m_depthProgram, "uColorTexture0" ), 0 );
  glUniform1i( glGetUniformLocation( m_depthProgram, "uSideColorTexture0" ), 6 );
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
  m_stats = {};
  beginPerformanceGpu( 0 );
  const auto& camera = renderQueue.camera();
  const auto center = camera.target();
  const auto key = glm::normalize( CameraView::sun );
  const CameraView view{ camera, renderQueue.aspectRatio() };
  const auto half = view.halfExtent();
  const auto shadowHalf = std::max( 15.0F, half.x + 4.2F );
  const auto lightMatrix =
      glm::ortho( -shadowHalf, shadowHalf, -shadowHalf, shadowHalf, .1F,
                  70.0F ) *
      glm::lookAt( center + key * 30.0F, center, glm::vec3{ 0, 0, 1 } );
  glBindFramebuffer( GL_FRAMEBUFFER, m_shadowFramebuffer );
  glViewport( 0, 0, shadowSize, shadowSize );
  glClear( GL_DEPTH_BUFFER_BIT );
  const auto previousTextureUploads = m_textureAtlas.uploads();
  const auto previousMeshUploads = m_meshUploads;
  prepareTextures( renderQueue );
  // Valid only during this render: the queue owns all submitted poses.
  const std::vector<glm::mat4>* uploadedPose = nullptr;

  glUseProgram( m_depthProgram );
  glUniformMatrix4fv( m_depthMatrix, 1, GL_FALSE,
                      glm::value_ptr( lightMatrix ) );
  glEnable( GL_POLYGON_OFFSET_FILL );
  glPolygonOffset( 1.5F, 2.0F );
  drawPrimitiveBatches( m_box, renderQueue.boxes(), true );
  drawPrimitiveBatches( m_sphere, renderQueue.spheres(), true );
  drawModels( renderQueue.visible(), true, uploadedPose );
  const auto& casters = renderQueue.shadowCasters();
  drawPrimitiveBatches( m_box, casters.boxes, true );
  drawPrimitiveBatches( m_sphere, casters.spheres, true );
  drawModels( casters, true, uploadedPose );
  glDisable( GL_POLYGON_OFFSET_FILL );
  m_stats.shadowDrawCalls = m_stats.drawCalls;
  m_stats.shadowTriangles = m_stats.triangles;
  endPerformanceGpu();
  beginPerformanceGpu( 1 );
  glBindFramebuffer( GL_FRAMEBUFFER, 0 );
  glViewport( 0, 0, renderQueue.width(), renderQueue.height() );
  glClearColor( .035F, .044F, .06F, 1.0F );
  glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
  glUseProgram( m_program );
  glUniform1i( m_normalEnabled, renderQueue.normalMapping() ? 1 : 0 );
  glUniformMatrix4fv( m_lightMatrix, 1, GL_FALSE,
                      glm::value_ptr( lightMatrix ) );
  const auto eye = camera.eye();
  const auto matrix =
      glm::ortho( -half.x, half.x, -half.y, half.y, camera.nearPlane(), camera.farPlane() ) *
      glm::lookAt( eye, center, camera.up() );
  glUniformMatrix4fv( m_viewProjection, 1, GL_FALSE, glm::value_ptr( matrix ) );
  glUniform3fv( m_camera, 1, glm::value_ptr( eye ) );
  glUniform3fv( m_cameraTarget, 1, glm::value_ptr( center ) );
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
  drawModels( renderQueue.visible(), false, uploadedPose );
  drawPrimitiveBatches( m_particle, renderQueue.particles(), false );
  glEnable( GL_BLEND );
  glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
  glDepthMask( GL_FALSE );
  drawOrderedPrimitives( m_quad, renderQueue.quads() );
  drawTransparent( renderQueue, glm::normalize( eye - center ) );
  glDepthMask( GL_TRUE );
  glDisable( GL_BLEND );
  glBindVertexArray( 0 );
  endPerformanceGpu();
  m_stats.meshUploads = m_meshUploads - previousMeshUploads;
  m_stats.textureUploads = m_textureAtlas.uploads() - previousTextureUploads;
  if ( previousTextureUploads != m_textureAtlas.uploads() || previousMeshUploads != m_meshUploads )
    std::cout << "GPU uploads: " << m_meshUploads << " meshes, "
              << m_textureAtlas.uploads() << " textures, " << m_textureAtlas.pageCount()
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
      glDeleteBuffers( 1, &part.batch.skin );
      glDeleteBuffers( 1, &part.batch.indices );
      glDeleteBuffers( 1, &part.batch.instances );
    }
  }
  m_models.clear();
  for ( const auto& group : m_materialGroups ) glDeleteTextures( 1, &group.table );
  m_materialGroups.clear();
  m_materialSlots.clear();
  m_primitiveRuns.clear();
  m_drawInstances.clear();
  m_boundMaterialTable = 0;
  m_textureAtlas.terminate();
  glDeleteTextures( 1, &m_defaultMaterialTable );
  glDeleteTextures( 1, &m_jointTexture );
  m_jointTexture = 0;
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
  m_defaultMaterialTable = 0;
  m_meshUploads = 0;
  m_program = 0;
}
}  // namespace engine
