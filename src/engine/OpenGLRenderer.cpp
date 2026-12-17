#include "engine/OpenGLRenderer.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <bit>
#include <array>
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
#include <numbers>
#include <limits>
#include <vector>
#include <utility>

#include "engine/IsoView.h"
#include "engine/RenderQueue.h"
#include "engine/Model3D.h"
#include "engine/Mesh3D.h"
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
layout(location=7) in vec3 aVertexColor;
uniform mat4 uViewProjection;
uniform float uModelStyle;
uniform mat4 uLightMatrix;
out vec4 vShadow;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec3 vVertexColor;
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
  vLayer=uModelStyle>0.?uModelStyle:iRotationMaterial.w;
  if(vLayer>=40.){
    vLayer-=40.;
    vec2 size=vec2(512.);
    if(vLayer==18.) size=vec2(144.,52.);
    else if(vLayer==19.) size=vec2(144.,61.);
    else if(vLayer==20.) size=vec2(64.,32.);
    else if(vLayer==21.) size=vec2(144.,75.);
    else if(vLayer==22.) size=vec2(256.,512.);
    else if(vLayer==23.) size=vec2(144.,26.);
    if(vLayer>=18.&&vLayer<=24.) vUV=(vec2(.5)+aUV*(size-vec2(1.)))/512.;
    vColor=iColor;
    vShadow=uLightMatrix*vec4(vWorld,1.);
    gl_Position=uViewProjection*vec4(vWorld,1.);
    return;
  }
  // Object-specific surface artwork on selected local box faces.
  if(vLayer==7.||vLayer==16.||vLayer==39.){
    if(aNormal.z<.5) vLayer=14.;
  }else if(vLayer==18.){
    if(abs(aNormal.y)<.5) vLayer=4.;
  }else if(vLayer==19.){
    if(aNormal.z<.5) vLayer=abs(aNormal.y)>.5?23.:4.;
  }else if(vLayer==20.){
    if(aNormal.z>.5) vLayer=24.;
    else if(abs(aNormal.x)<.5) vLayer=4.;
  }else if(vLayer==21.){
    if(aNormal.z<.5) vLayer=4.;
  }else if(vLayer==22.){
    if(aNormal.y>-.5) vLayer=14.;
  }else if(vLayer==23.){
    if(abs(aNormal.y)<.5) vLayer=14.;
  }
  // Surface UVs remain fixed as contiguous wall spans are cut apart.
  // Selector 29 blends timber variants; selector 38 is reusable masonry.
  if(vLayer==1.||vLayer==29.||vLayer==38.){
    vec3 n=abs(vNormal);
    if(n.z>.5) vUV=vWorld.xy*.75;
    else if(n.x>.5) vUV=vec2(vWorld.y,vWorld.z)*.75;
    else vUV=vec2(vWorld.x,vWorld.z)*.75;
  }else if(vLayer==5.||vLayer==6.){
    if(abs(vNormal.z)>.95) vUV=vWorld.xy*(vLayer==5.?.25:.65);
  }else if(vLayer==2.||vLayer==8.||vLayer==14.){
    vec3 n=abs(aNormal);
    vec2 span=n.z>.5?iScale.xy:(n.x>.5?iScale.yz:iScale.xz);
    vUV=aUV*max(span*.70,vec2(1.));
  }
  vec2 artSize=vec2(512.);
  if(vLayer==7.||vLayer==16.||vLayer==39.) artSize=vec2(512.,268.);
  else if(vLayer==18.) artSize=vec2(144.,52.);
  else if(vLayer==19.) artSize=vec2(144.,61.);
  else if(vLayer==20.) artSize=vec2(64.,32.);
  else if(vLayer==21.) artSize=vec2(144.,75.);
  else if(vLayer==22.) artSize=vec2(256.,512.);
  else if(vLayer==23.) artSize=vec2(144.,26.);
  else if(vLayer==24.) artSize=vec2(16.,64.);
  if(vLayer==7.||vLayer==16.||vLayer==39.||(vLayer>=18.&&vLayer<=24.))
    vUV=(vec2(.5)+aUV*(artSize-vec2(1.)))/512.;
  if(vLayer>=30.&&vLayer<=33.){
    float index=vLayer-30.;
    vec2 origin=vec2(mod(index,2.),floor(index/2.))*256.;
    vUV=(origin+vec2(8.5)+aUV*239.)/512.;
  }
  if(vLayer==34.) vUV=(vec2(.5)+aUV*511.)/512.;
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
in vec3 vVertexColor;
flat in vec4 vColor;
flat in float vLayer;
uniform sampler2DArray uAlbedo;
uniform sampler2DArray uNormal;
uniform bool uNormalEnabled;
uniform float uModelColorLayer;
uniform float uModelNormalLayer;
uniform vec4 uModelColorRegion;
uniform vec4 uModelNormalRegion;
uniform bool uModelHasNormal;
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
float normalStrength(float layer){
  if(layer==1.||layer==30.) return 1.15;
  if(layer==7.||layer==16.||layer==31.) return 1.35;
  if(layer==5.||layer==25.) return .55;
  if(layer==26.||layer==15.) return .7;
  if(layer>=18.&&layer<=24.) return .75;
  return 1.;
}
void main(){
  // Selector 80 reaches this effect as layer 40 through the raw-UV branch.
  if(vLayer==40.){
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
  if(vLayer==35.){
    vec2 p=vUV*2.-1.;
    float r=length(p);
    float detail=.82+.18*sin(p.x*11.+sin(p.y*8.))*cos(p.y*9.);
    float opacity=(1.-smoothstep(.15,1.,r))*detail*vColor.a;
    if(opacity<.012) discard;
    outColor=vec4(vColor.rgb,opacity);
    return;
  }
  if(vLayer==36.){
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
  float baseLayer=vLayer==29.?1.:vLayer;
  if(vLayer>=30.&&vLayer<=33.) baseLayer=29.;
  if(vLayer==37.) baseLayer=17.;
  if(vLayer==38.) baseLayer=30.;
  if(vLayer==39.) baseLayer=31.;

  // Layer 41 uses opaque, interpolated linear glTF vertex colors.
  bool vertexColored=vLayer==41.;
  if(vertexColored) baseLayer=0.;
  bool genericMaterial=vLayer==42.;
  vec2 colorUV=genericMaterial?uModelColorRegion.xy+fract(vUV)*uModelColorRegion.zw:vUV;
  vec2 normalUV=genericMaterial?uModelNormalRegion.xy+fract(vUV)*uModelNormalRegion.zw:vUV;
  vec4 texel=vertexColored?vec4(1.):texture(uAlbedo,vec3(colorUV,genericMaterial?uModelColorLayer:baseLayer));
  vec3 bump=(vertexColored||(genericMaterial&&!uModelHasNormal))?vec3(0.,0.,1.):texture(uNormal,vec3(normalUV,genericMaterial?uModelNormalLayer:baseLayer)).rgb*2.-1.;
  bump.xy*=genericMaterial?1.:normalStrength(baseLayer);
  vec3 surfaceColor=vertexColored?max(vVertexColor,vec3(0.)):pow(max(texel.rgb,vec3(0.)),vec3(2.2));
  float weight=0.;
  float secondaryLayer=25.;
  if(vLayer==5.&&geometricNormal.z>.95){
    // Fade the original courtyard into branching dirt tracks in world space.
    vec2 maskUV=clamp((vWorld.xy+25.)/50.,vec2(.5/512.),vec2(511.5/512.));
    vec2 world=vWorld.xy;
    float outer=smoothstep(17.,25.,max(abs(world.x),abs(world.y)));
    vec2 tracks=abs(world+1.5*sin(world.yx*.14));
    float edge=.26*sin(world.x*3.1)*cos(world.y*2.7);
    float path=1.-smoothstep(1.1,2.4,min(tracks.x,tracks.y)+edge);
    weight=mix(texture(uAlbedo,vec3(maskUV,27.)).r,path*.83,outer);
  }else if(vLayer==29.&&abs(geometricNormal.z)<.5){
    // World-aligned wall masks stay fixed when the destructible spans split.
    vec2 maskUV=vec2(vUV.x/(.75*7.),clamp(vWorld.z/2.8,.5/512.,511.5/512.));
    weight=texture(uAlbedo,vec3(maskUV,28.)).r;
    secondaryLayer=26.;
  }
  if((vLayer==5.&&geometricNormal.z>.95)||(vLayer==29.&&abs(geometricNormal.z)<.5)){
    vec3 otherColor=texture(uAlbedo,vec3(vUV,secondaryLayer)).rgb;
    vec3 otherNormal=texture(uNormal,vec3(vUV,secondaryLayer)).rgb*2.-1.;
    surfaceColor=mix(surfaceColor,pow(max(otherColor,vec3(0.)),vec3(2.2)),weight);
    otherNormal.xy*=normalStrength(secondaryLayer);
    bump=normalize(mix(normalize(bump),normalize(otherNormal),weight));
  }

  if(!vertexColored && uNormalEnabled && max(dot(T,T),dot(B,B))>1.e-10) N=normalize(mat3(T*inv,B*inv,N)*bump);
  if(texel.a<.035) discard;
  vec3 base=surfaceColor*pow(max(vColor.rgb,vec3(0.)),vec3(2.2));
  vec3 viewDir=normalize(uCamera-vWorld);
  vec3 key=normalize(vec3(-.6,-.4,1.));
  float shadow=visibility(geometricNormal,key);
  vec3 lit=base*(uAmbient+vec3(.68,.72,.83)*max(dot(N,key),0.)*shadow);
  float gloss=(vLayer==37.)?.17:(vLayer==3.||vLayer==13.)?.32:((vLayer==5.||vLayer==25.||vLayer==15.)?.008:.075);
  lit+=vec3(gloss)*pow(max(dot(N,normalize(key+viewDir)),0.),24.)*shadow;
  for(int i=0;i<uLightCount;i++){
    vec3 d=uLightPositions[i].xyz-vWorld;
    float dist=length(d);
    float a=max(0.,1.-dist/max(uLightPositions[i].w,.01));
    vec3 L=d/max(dist,.001);
    float diffuse=max(dot(N,L),0.);
    float spec=pow(max(dot(N,normalize(L+viewDir)),0.),20.);
    lit+=(base*diffuse+spec*((vLayer==5.||vLayer==25.||vLayer==15.)?.012:.12))*uLightColors[i].rgb*uLightColors[i].w*a*a;
  }
  lit+=vColor.rgb*vColor.a;
  float fog=smoothstep(12.,23.,distance(vWorld.xy,uCamera.xy-vec2(12.,-12.)));
  lit=mix(lit,vec3(.09,.12,.17),fog*.25);
  if(vLayer>=9.&&vLayer<=12.){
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
    glGetShaderInfoLog( shader, static_cast<GLsizei>( log.size() ), nullptr, log.data() );
    std::cerr << log.data() << '\n';
    glDeleteShader( shader );
    return 0;
  }
  return shader;
}

auto appendVertex( std::vector<float>& data, glm::vec3 p, glm::vec3 n, glm::vec2 uv ) -> void
{
  data.insert( data.end(), {p.x,p.y,p.z,n.x,n.y,n.z,uv.x,uv.y} );
}

auto boxVertices() -> std::vector<float>
{
  std::vector<float> data;
  constexpr std::array normals{glm::vec3{1,0,0},glm::vec3{-1,0,0},
    glm::vec3{0,1,0},glm::vec3{0,-1,0},glm::vec3{0,0,1},glm::vec3{0,0,-1}};
  constexpr std::array corners{glm::vec2{0,0},glm::vec2{1,0},glm::vec2{1,1},
    glm::vec2{0,0},glm::vec2{1,1},glm::vec2{0,1}};
  for (const auto& n : normals)
  {
    const auto u = glm::normalize(glm::cross(std::abs(n.z) > .5F ? glm::vec3{0,1,0} : glm::vec3{0,0,1},n));
    const auto v = glm::cross(n,u);
    for (const auto& uv : corners)
    {
      appendVertex(data,n*.5F+u*(uv.x-.5F)+v*(uv.y-.5F),n,uv);
    }
  }
  return data;
}

auto sphereVertices( int rings = 12, int slices = 16 ) -> std::vector<float>
{
  std::vector<float> data;
  constexpr float pi=std::numbers::pi_v<float>;
  constexpr std::array corners{glm::vec2{0,0},glm::vec2{1,0},glm::vec2{1,1},
    glm::vec2{0,0},glm::vec2{1,1},glm::vec2{0,1}};
  for (int j=0;j<rings;++j)
  {
    for (int i=0;i<slices;++i)
    {
      for (const auto& corner : corners)
      {
        const glm::vec2 uv{(static_cast<float>(i)+corner.x)/static_cast<float>(slices),
          (static_cast<float>(j)+corner.y)/static_cast<float>(rings)};
        const auto theta=uv.x*2.0F*pi;
        const auto phi=uv.y*pi;
        const glm::vec3 n{std::sin(phi)*std::cos(theta),std::sin(phi)*std::sin(theta),std::cos(phi)};
        appendVertex(data,n*.5F,n,uv);
      }
    }
  }
  return data;
}

constexpr int textureSize=512;
constexpr int layers=32;
constexpr GLsizei shadowSize=2048;
constexpr auto depthSource=R"GLSL(#version 300 es
precision highp float;
void main(){}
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
  constexpr std::array corners{glm::vec2{0,0},glm::vec2{1,0},glm::vec2{1,1},
    glm::vec2{0,0},glm::vec2{1,1},glm::vec2{0,1}};
  for (const auto& uv : corners)
  {
    appendVertex(data,{uv.x-.5F,uv.y-.5F,0},{0,0,1},uv);
  }
  return data;
}
} // namespace

OpenGLRenderer::~OpenGLRenderer() = default;

auto OpenGLRenderer::initializeBatch(Batch& batch,const std::vector<float>& vertices,
                                      bool vertexColors) -> void
{
  const auto elements=vertexColors?11U:8U;
  batch.vertexCount=static_cast<GLsizei>(vertices.size()/elements);
  glGenVertexArrays(1,&batch.vao);
  glGenBuffers(1,&batch.vertices);
  glGenBuffers(1,&batch.instances);
  glBindVertexArray(batch.vao);
  glBindBuffer(GL_ARRAY_BUFFER,batch.vertices);
  glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertices.size()*sizeof(float)),vertices.data(),GL_STATIC_DRAW);
  const auto stride=static_cast<GLsizei>(elements*sizeof(float));
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride,nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(3U*sizeof(float))); // NOLINT(performance-no-int-to-ptr) - OpenGL buffer byte offset
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(6U*sizeof(float))); // NOLINT(performance-no-int-to-ptr) - OpenGL buffer byte offset
  if (vertexColors)
  {
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7,3,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(8U*sizeof(float))); // NOLINT(performance-no-int-to-ptr) - OpenGL buffer byte offset
  }
  glBindBuffer(GL_ARRAY_BUFFER,batch.instances);
  // Allocate instance storage on demand, rather than reserving 60000 for every model part.
  constexpr std::array offsets{offsetof(Instance,position),offsetof(Instance,scale),
    offsetof(Instance,rotationMaterial),offsetof(Instance,color),
    offsetof(Instance,world),offsetof(Instance,world)+sizeof(glm::vec4),
    offsetof(Instance,world)+2U*sizeof(glm::vec4),offsetof(Instance,world)+3U*sizeof(glm::vec4)};
  for (GLuint i=0;i<offsets.size();++i)
  {
    const auto location=i+(i<4U?3U:4U);
    glEnableVertexAttribArray(location);
    glVertexAttribPointer(location,i<2U?3:4,GL_FLOAT,GL_FALSE,static_cast<GLsizei>(sizeof(Instance)),
      reinterpret_cast<const void*>(offsets[i])); // NOLINT(performance-no-int-to-ptr) - OpenGL buffer byte offset
    glVertexAttribDivisor(location,1);
  }
  glBindVertexArray(0);
}

auto OpenGLRenderer::drawBatch(const Batch& batch,const std::vector<Instance>& instances) -> void
{
  if (instances.empty())
  {
    return;
  }
  const auto count=instances.size();
  if(count>static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max())/sizeof(Instance)){
    std::cerr<<"Instance buffer exceeds GL address space\n";return;
  }
  glBindVertexArray(batch.vao);
  glBindBuffer(GL_ARRAY_BUFFER,batch.instances);
  if (count>batch.instanceCapacity)
  {
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(count*sizeof(Instance)),instances.data(),GL_STREAM_DRAW);
    batch.instanceCapacity=count;
  }
  else
  {
    glBufferSubData(GL_ARRAY_BUFFER,0,static_cast<GLsizeiptr>(count*sizeof(Instance)),instances.data());
  }
  if(batch.indexCount>0) glDrawElementsInstanced(GL_TRIANGLES,batch.indexCount,GL_UNSIGNED_INT,nullptr,static_cast<GLsizei>(count));
  else glDrawArraysInstanced(GL_TRIANGLES,0,batch.vertexCount,static_cast<GLsizei>(count));
}

auto OpenGLRenderer::legacyLayer( const Material& material ) const -> int
{
  if ( !material.albedo || !material.normalMap ) return -1;
  for ( std::size_t i = 0; i < m_surfaces.size(); ++i )
  {
    const auto& surface = m_surfaces.at( i );
    if ( surface.albedo->id == material.albedo->id &&
         surface.normalMap->id == material.normalMap->id )
      return static_cast<int>( i );
  }
  return -1;
}

auto OpenGLRenderer::initializeModel( ModelID id ) -> bool
{
  if ( id >= m_resources.size() || !m_resources.at( id ) ) return false;
  ModelParts parts;
  for ( const auto& mesh : m_resources.at( id )->meshes )
  {
    const Mesh3D& source = mesh.geometry;
    const auto layer = legacyLayer( mesh.material );
    const bool colored = source.hasVertexColors || !mesh.material.albedo;
    auto& part = parts.emplace_back();
    part.material = colored ? 81.0F : ( layer >= 0 ? static_cast<float>( layer ) + 40.0F : 82.0F );
    part.albedo = mesh.material.albedo ? mesh.material.albedo->id : 0U;
    part.normal = mesh.material.normalMap ? mesh.material.normalMap->id : 0U;
    std::vector<float> vertices;
    vertices.reserve(source.vertices.size()*(colored?11U:8U));
    for(const auto& vertex:source.vertices){
      vertices.insert( vertices.end(), { vertex.position.x, vertex.position.y,
          vertex.position.z, vertex.normal.x, vertex.normal.y, vertex.normal.z,
          vertex.uv.x, vertex.uv.y } );
      if ( colored )
      {
        const auto color = source.hasVertexColors ? vertex.color : mesh.material.baseColor;
        vertices.insert( vertices.end(), { color.r, color.g, color.b } );
      }
    }
    initializeBatch( part.batch, vertices, colored );
    if(!source.indices.empty()){
      auto& batch=part.batch;
      glBindVertexArray(batch.vao);
      glGenBuffers(1,&batch.indices);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,batch.indices);
      glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(source.indices.size()*sizeof(std::uint32_t)),source.indices.data(),GL_STATIC_DRAW);
      batch.indexCount=static_cast<GLsizei>(source.indices.size());
      glBindVertexArray(0);
    }
  }
  if(glGetError()!=GL_NO_ERROR){
    for(auto& part:parts){
      glDeleteVertexArrays(1,&part.batch.vao);
      glDeleteBuffers(1,&part.batch.vertices);
      glDeleteBuffers(1,&part.batch.indices);
      glDeleteBuffers(1,&part.batch.instances);
    }
    std::cerr<<"Mesh upload failed for resource "<<id<<'\n';return false;
  }
  m_models.emplace(id,std::move(parts));
  return true;
}

auto OpenGLRenderer::ensureLegacyTexture( std::size_t layer ) -> bool
{
  if ( layer >= m_surfaces.size() || layer >= m_uploaded.size() ||
       m_uploaded.at( layer ) ) return false;
  const auto& material = m_surfaces.at( layer );
  const std::array refs{ material.albedo, material.normalMap };
  for ( std::size_t i = 0; i < refs.size(); ++i )
  {
    glActiveTexture( GL_TEXTURE0 + static_cast<GLenum>( i ) );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_textures.at( i ) );
    const auto& texture = refs.at( i );
    const auto pixels = flippedPixels( *texture );
    glTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, 0, 0, static_cast<GLint>( layer ),
                     textureSize, textureSize, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                     pixels.data() );
    if ( texture->id >= m_gpuTextures.size() ) m_gpuTextures.resize( texture->id + 1U );
    auto& cached = m_gpuTextures.at( texture->id );
    if ( cached.handle == 0 )
      cached = { .handle = m_textures.at( i ), .layer = static_cast<GLint>( layer ),
                 .region = { .5F / 512.0F, .5F / 512.0F, 511.0F / 512.0F, 511.0F / 512.0F } };
  }
  m_uploaded.at( layer ) = true;
  return true;
}

auto OpenGLRenderer::bindLegacyTextures() const -> void
{
  for ( std::size_t i = 0; i < m_textures.size(); ++i )
  {
    glActiveTexture( GL_TEXTURE0 + static_cast<GLenum>( i ) );
    glBindTexture( GL_TEXTURE_2D_ARRAY, m_textures.at( i ) );
  }
}

auto OpenGLRenderer::prepareLegacyTextures( const RenderQueue& queue ) -> void
{
  if ( m_textures.front() == 0 )
  {
    glGenTextures( static_cast<GLsizei>( m_textures.size() ), m_textures.data() );
    bindLegacyTextures();
    for ( std::size_t i = 0; i < m_textures.size(); ++i )
    {
      glActiveTexture( GL_TEXTURE0 + static_cast<GLenum>( i ) );
      glTexStorage3D( GL_TEXTURE_2D_ARRAY, 10, GL_RGBA8, textureSize, textureSize, layers );
      setArrayParameters( true );
    }
  }

  bool changed = false;
  const auto load = [&]( int layer ) -> void
  {
    if ( layer >= 0 && layer < layers )
      changed = ensureLegacyTexture( static_cast<std::size_t>( layer ) ) || changed;
  };
  // The original surface shader can sample multiple layers for one primitive.
  const auto select = [&]( const std::vector<Instance>& instances ) -> void
  {
    for ( const auto& instance : instances )
    {
      const int layer = static_cast<int>( instance.rotationMaterial.w );
      if ( layer >= 40 )
      {
        load( layer - 40 );
        continue;
      }
      if ( layer == 29 ) { load( 1 ); load( 26 ); load( 28 ); }
      else if ( layer >= 30 && layer <= 33 ) load( 29 );
      else if ( layer == 37 ) load( 17 );
      else if ( layer == 38 ) load( 30 );
      else if ( layer == 39 ) { load( 31 ); load( 14 ); }
      else load( layer );
      if ( layer == 5 ) { load( 25 ); load( 27 ); }
      if ( layer == 7 || layer == 16 || layer == 22 || layer == 23 ) load( 14 );
      if ( layer >= 18 && layer <= 21 ) load( 4 );
      if ( layer == 19 ) load( 23 );
      if ( layer == 20 ) load( 24 );
    }
  };
  select( queue.boxes() );
  select( queue.spheres() );
  select( queue.quads() );
  select( queue.particles() );
  select( queue.transparent() );
  for ( std::size_t id = 0; id < queue.visible().models.size(); ++id )
  {
    if ( queue.visible().models.at( id ).empty() ) continue;
    const auto found = m_models.find( id );
    if ( found == m_models.end() ) continue;
    for ( const auto& part : found->second )
      if ( part.material < 81.0F ) load( static_cast<int>( part.material ) - 40 );
  }
  bindLegacyTextures();
  if ( changed )
  {
    for ( std::size_t i = 0; i < m_textures.size(); ++i )
    {
      glActiveTexture( GL_TEXTURE0 + static_cast<GLenum>( i ) );
      glGenerateMipmap( GL_TEXTURE_2D_ARRAY );
    }
  }
}

auto OpenGLRenderer::gpuTexture( TextureID id ) -> GPUTexture
{
  if ( id == 0 ) return {};
  if ( id < m_gpuTextures.size() && m_gpuTextures.at( id ).handle != 0 )
    return m_gpuTextures.at( id );
  const auto texture = m_textureStore.get( id );
  if ( !texture ) return {};
  if ( id >= m_gpuTextures.size() ) m_gpuTextures.resize( id + 1U );
  auto& cached = m_gpuTextures.at( id );

  // Small textures share a backend-owned array page, with a UV subregion
  // if the resource does not fill the size class.
  GLint maximum{};
  glGetIntegerv( GL_MAX_TEXTURE_SIZE, &maximum );
  if ( maximum <= 0 || std::cmp_greater( texture->width, maximum ) ||
       std::cmp_greater( texture->height, maximum ) ) return {};
  const auto width = static_cast<GLsizei>( std::min( std::bit_ceil( texture->width ),
                                                static_cast<std::size_t>( maximum ) ) );
  const auto height = static_cast<GLsizei>( std::min( std::bit_ceil( texture->height ),
                                                 static_cast<std::size_t>( maximum ) ) );
  auto page = std::ranges::find_if( m_texturePages, [&]( const TexturePage& item ) -> bool
  {
    return item.width == width && item.height == height && item.used < item.capacity;
  } );
  if ( page == m_texturePages.end() )
  {
    const auto pixels = static_cast<std::size_t>( width ) * static_cast<std::size_t>( height );
    const auto capacity = static_cast<GLsizei>( std::clamp(
        std::size_t{ 4194304 } / pixels, std::size_t{ 1 }, std::size_t{ 16 } ) );
    TexturePage resource{ .handle = 0, .width = width, .height = height,
                          .used = 0, .capacity = capacity };
    glGenTextures( 1, &resource.handle );
    glBindTexture( GL_TEXTURE_2D_ARRAY, resource.handle );
    glTexStorage3D( GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, width, height, capacity );
    setArrayParameters( false );
    m_texturePages.push_back( resource );
    page = m_texturePages.end() - 1;
  }
  const auto pixels = flippedPixels( *texture );
  glBindTexture( GL_TEXTURE_2D_ARRAY, page->handle );
  glTexSubImage3D( GL_TEXTURE_2D_ARRAY, 0, 0, 0, page->used,
                   static_cast<GLsizei>( texture->width ),
                   static_cast<GLsizei>( texture->height ), 1,
                   GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
  if ( glGetError() != GL_NO_ERROR ) return {};
  const auto w = static_cast<float>( width );
  const auto h = static_cast<float>( height );
  cached = { .handle = page->handle, .layer = page->used,
      .region = { .5F / w, .5F / h,
                  static_cast<float>( texture->width - 1U ) / w,
                  static_cast<float>( texture->height - 1U ) / h } };
  ++page->used;
  return cached;
}

auto OpenGLRenderer::drawModels( const OpaqueInstances& batches, bool depth ) -> void
{
  for ( std::size_t id = 0; id < batches.models.size(); ++id )
  {
    const auto& instances = batches.models.at( id );
    if ( instances.empty() ) continue;
    if ( !m_models.contains( id ) && !initializeModel( id ) ) continue;
    for ( const auto& part : m_models.at( id ) )
    {
      if(!depth)glUniform1f(m_modelStyle,part.material);
      if ( !depth && part.material == 82.0F )
      {
        glActiveTexture( GL_TEXTURE0 );
        const auto color = gpuTexture( part.albedo );
        if ( color.handle == 0 ) continue;
        glBindTexture( GL_TEXTURE_2D_ARRAY, color.handle );
        glUniform1f( m_modelColorLayer, static_cast<float>( color.layer ) );
        glUniform4fv( m_modelColorRegion, 1, glm::value_ptr( color.region ) );
        glActiveTexture( GL_TEXTURE1 );
        const auto normal = gpuTexture( part.normal );
        glBindTexture( GL_TEXTURE_2D_ARRAY, normal.handle != 0 ? normal.handle : color.handle );
        glUniform1f( m_modelNormalLayer, static_cast<float>( normal.layer ) );
        glUniform4fv( m_modelNormalRegion, 1, glm::value_ptr( normal.region ) );
        glUniform1i( m_modelHasNormal, normal.handle != 0 ? 1 : 0 );
      }
      else if ( !depth ) bindLegacyTextures();
      drawBatch( part.batch, instances );
    }
  }
  if(!depth){glUniform1f(m_modelStyle,0.F);bindLegacyTextures();}
}

auto OpenGLRenderer::initialize() -> bool
{
  const auto vs=compileShader(GL_VERTEX_SHADER,vertexSource);
  const auto fs=compileShader(GL_FRAGMENT_SHADER,fragmentSource);
  if (vs==0 || fs==0)
  {
    glDeleteShader(vs);
    glDeleteShader(fs);
    return false;
  }
  m_program=glCreateProgram();
  glAttachShader(m_program,vs);
  glAttachShader(m_program,fs);
  glLinkProgram(m_program);
  glDeleteShader(vs);
  glDeleteShader(fs);
  GLint linked{};
  glGetProgramiv(m_program,GL_LINK_STATUS,&linked);
  if (linked==GL_FALSE)
  {
    std::array<char,2048> log{};
    glGetProgramInfoLog(m_program,static_cast<GLsizei>(log.size()),nullptr,log.data());
    std::cerr<<log.data()<<'\n';
    return false;
  }
  glUseProgram(m_program);
  m_viewProjection=glGetUniformLocation(m_program,"uViewProjection");
  m_camera=glGetUniformLocation(m_program,"uCamera");
  m_lightPositions=glGetUniformLocation(m_program,"uLightPositions[0]");
  m_lightColors=glGetUniformLocation(m_program,"uLightColors[0]");
  m_lightCount=glGetUniformLocation(m_program,"uLightCount");
  m_ambient=glGetUniformLocation(m_program,"uAmbient");
  glUniform1i(glGetUniformLocation(m_program,"uAlbedo"),0);
  glUniform1i(glGetUniformLocation(m_program,"uNormal"),1);
  m_normalEnabled=glGetUniformLocation(m_program,"uNormalEnabled");
  m_modelStyle=glGetUniformLocation(m_program,"uModelStyle");
  m_modelColorLayer = glGetUniformLocation( m_program, "uModelColorLayer" );
  m_modelNormalLayer = glGetUniformLocation( m_program, "uModelNormalLayer" );
  m_modelColorRegion = glGetUniformLocation( m_program, "uModelColorRegion" );
  m_modelNormalRegion = glGetUniformLocation( m_program, "uModelNormalRegion" );
  m_modelHasNormal = glGetUniformLocation( m_program, "uModelHasNormal" );
  initializeBatch(m_box,boxVertices());
  initializeBatch(m_sphere,sphereVertices());
  initializeBatch(m_quad,quadVertices());
  initializeBatch( m_particle, sphereVertices( 4, 6 ) );
  const auto dvs=compileShader(GL_VERTEX_SHADER,vertexSource);
  const auto dfs=compileShader(GL_FRAGMENT_SHADER,depthSource);
  if (dvs==0 || dfs==0)
  {
    glDeleteShader(dvs);
    glDeleteShader(dfs);
    return false;
  }
  m_depthProgram=glCreateProgram();
  glAttachShader(m_depthProgram,dvs);
  glAttachShader(m_depthProgram,dfs);
  glLinkProgram(m_depthProgram);
  glDeleteShader(dvs);
  glDeleteShader(dfs);
  glGetProgramiv(m_depthProgram,GL_LINK_STATUS,&linked);
  if (linked==GL_FALSE)
  {
    return false;
  }
  m_depthMatrix=glGetUniformLocation(m_depthProgram,"uViewProjection");
  m_lightMatrix=glGetUniformLocation(m_program,"uLightMatrix");
  glUniform1i(glGetUniformLocation(m_program,"uShadow"),2);
  glGenTextures(1,&m_shadowTexture);
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D,m_shadowTexture);
  glTexStorage2D(GL_TEXTURE_2D,1,GL_DEPTH_COMPONENT24,shadowSize,shadowSize);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1,&m_shadowFramebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER,m_shadowFramebuffer);
  glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,m_shadowTexture,0);
  constexpr GLenum none=GL_NONE;
  glDrawBuffers(1,&none);
  glReadBuffer(GL_NONE);
  const auto complete=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
  glBindFramebuffer(GL_FRAMEBUFFER,0);
  if (!complete || glGetError()!=GL_NO_ERROR)
  {
    std::cerr<<"Shadow framebuffer initialization failed\n";
    return false;
  }
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDisable(GL_CULL_FACE);
  glViewport(0,0,1024,768);
  return true;
}


auto OpenGLRenderer::render(const RenderQueue& renderQueue) -> void
{
  const auto center=renderQueue.camera();
  const auto key = glm::normalize( IsoView::sun );
  const IsoView view{ center, renderQueue.aspectRatio() };
  const auto half = view.halfExtent();
  const auto shadowHalf = std::max( 15.0F, half.x + 4.2F );
  const auto lightMatrix=glm::ortho(-shadowHalf,shadowHalf,-shadowHalf,shadowHalf,.1F,70.0F)*
    glm::lookAt(center+key*30.0F,center,glm::vec3{0,0,1});
  glBindFramebuffer(GL_FRAMEBUFFER,m_shadowFramebuffer);
  glViewport(0,0,shadowSize,shadowSize);
  glClear(GL_DEPTH_BUFFER_BIT);
  glUseProgram(m_depthProgram);
  glUniformMatrix4fv(m_depthMatrix,1,GL_FALSE,glm::value_ptr(lightMatrix));
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.5F,2.0F);
  drawBatch(m_box,renderQueue.boxes());
  drawBatch(m_sphere,renderQueue.spheres());
  drawModels( renderQueue.visible(), true );
  const auto& casters = renderQueue.shadowCasters();
  drawBatch( m_box, casters.boxes );
  drawBatch( m_sphere, casters.spheres );
  drawModels( casters, true );
  glDisable(GL_POLYGON_OFFSET_FILL);
  glBindFramebuffer(GL_FRAMEBUFFER,0);
  glViewport( 0, 0, renderQueue.width(), renderQueue.height() );
  glClearColor(.035F,.044F,.06F,1.0F);
  glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  glUseProgram(m_program);
  glUniform1i(m_normalEnabled,renderQueue.normalMapping()?1:0);
  glUniformMatrix4fv(m_lightMatrix,1,GL_FALSE,glm::value_ptr(lightMatrix));
  const auto eye = center + IsoView::eyeOffset;
  const auto matrix =
      glm::ortho( -half.x, half.x, -half.y,
                  half.y, .1F, 65.0F ) *
      glm::lookAt( eye, center, glm::vec3{ 0, 0, 1 } );
  glUniformMatrix4fv(m_viewProjection,1,GL_FALSE,glm::value_ptr(matrix));
  glUniform3fv(m_camera,1,glm::value_ptr(eye));
  std::array<glm::vec4,maxPointLights> positions{};
  std::array<glm::vec4,maxPointLights> colors{};
  for (std::size_t i=0;i<positions.size();++i)
  {
    positions[i]=renderQueue.lights()[i].positionRadius;
    colors[i]=renderQueue.lights()[i].colorStrength;
  }
  const auto ambient=renderQueue.ambient();
  glUniform3fv(m_ambient,1,glm::value_ptr(ambient));
  glUniform1i(m_lightCount,static_cast<GLint>(renderQueue.lightCount()));
  glUniform4fv(m_lightPositions,static_cast<GLsizei>(positions.size()),glm::value_ptr(positions.front()));
  glUniform4fv(m_lightColors,static_cast<GLsizei>(colors.size()),glm::value_ptr(colors.front()));
  prepareLegacyTextures( renderQueue );
  drawBatch(m_box,renderQueue.boxes());
  drawBatch(m_sphere,renderQueue.spheres());
  drawModels( renderQueue.visible(), false );
  drawBatch( m_particle, renderQueue.particles() );
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  drawBatch(m_quad,renderQueue.quads());
  auto transparent=renderQueue.transparent();
  const auto viewDirection=glm::normalize(eye-center);
  std::ranges::sort(transparent,[viewDirection](const Instance& a,const Instance& b) -> bool
  {
    return glm::dot(a.position,viewDirection)<glm::dot(b.position,viewDirection);
  });
  drawBatch(m_quad,transparent);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glBindVertexArray(0);
}

auto OpenGLRenderer::terminate() -> void
{
  for (const auto* batch : {&m_box,&m_sphere,&m_quad,&m_particle})
  {
    glDeleteVertexArrays(1,&batch->vao);
    glDeleteBuffers(1,&batch->vertices);
    glDeleteBuffers(1,&batch->instances);
  }
  for (auto& entry : m_models)
  {
    for (auto& part : entry.second)
    {
      glDeleteVertexArrays(1,&part.batch.vao);
      glDeleteBuffers(1,&part.batch.vertices);
      glDeleteBuffers(1,&part.batch.indices);
      glDeleteBuffers(1,&part.batch.instances);
    }
  }
  m_models.clear();
  for ( const auto& page : m_texturePages ) glDeleteTextures( 1, &page.handle );
  m_texturePages.clear();
  m_gpuTextures.clear();
  m_uploaded = {};
  glDeleteTextures(static_cast<GLsizei>(m_textures.size()),m_textures.data());
  glDeleteProgram(m_program);
  glDeleteProgram(m_depthProgram);
  glDeleteFramebuffers(1,&m_shadowFramebuffer);
  glDeleteTextures(1,&m_shadowTexture);
  m_box={};
  m_sphere={};
  m_quad={};
  m_particle={};
  m_depthProgram=0;
  m_shadowFramebuffer=0;
  m_shadowTexture=0;
  m_textures={};
  m_program=0;
}
} // namespace engine
