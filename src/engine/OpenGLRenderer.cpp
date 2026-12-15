#include "engine/OpenGLRenderer.h"

#include <GLES3/gl3.h>
#include <png.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numbers>
#include <span>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "engine/RenderQueue.h"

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
layout(location=4) in vec3 iScale;
layout(location=5) in vec4 iRotationMaterial;
layout(location=6) in vec4 iColor;
uniform mat4 uViewProjection;
uniform mat4 uLightMatrix;
out vec4 vShadow;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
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
  vUV=aUV;
  vLayer=iRotationMaterial.w;
  if(vLayer>=14.&&vLayer<=17.&&aNormal.z<.9) vLayer=2.;
  if(vLayer==1.){
    vec3 n=abs(vNormal);
    if(n.z>.5) vUV=vWorld.xy*.30;
    else if(n.x>.5) vUV=vec2(vWorld.y,vWorld.z)*.30;
    else vUV=vec2(vWorld.x,vWorld.z)*.30;
  }else if(vLayer==5.||vLayer==6.){
    if(abs(vNormal.z)>.95) vUV=vWorld.xy*.48;
  }else if(vLayer==2.||vLayer==8.){
    vec3 n=abs(aNormal);
    vec2 span=n.z>.5?iScale.xy:(n.x>.5?iScale.yz:iScale.xz);
    vUV=aUV*max(span*.70,vec2(1.));
  }
  // Directional sprite artwork in the fixed isometric image plane.
  vec3 right=vec3(.7071068,.7071068,0.);
  vec3 up=normalize(vec3(-.485,.485,.728));
  if(vLayer>=22.&&vLayer<=66.){
    vec3 f=vec3(c.x,s.x,0.);
    vec2 dir=normalize(vec2(dot(f,right),dot(f,up)));
    vec2 a=aPosition.xy*iScale.xy;
    vec2 b=vec2(dir.x*a.x-dir.y*a.y,dir.y*a.x+dir.x*a.y);
    vWorld=iPosition+right*b.x+up*b.y;
    vNormal=normalize(cross(right,up));
  }else if(vLayer>=68.){
    vWorld=iPosition+right*(aPosition.x*iScale.x)+up*((aPosition.y+.5)*iScale.y);
    vNormal=normalize(cross(right,up));
  }
  vColor=iColor;
  vShadow=uLightMatrix*vec4(vWorld,1.);
  gl_Position=uViewProjection*vec4(vWorld,1.);
})GLSL";
constexpr auto fragmentSource = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
precision highp sampler2D;
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
flat in vec4 vColor;
flat in float vLayer;
uniform sampler2DArray uAlbedo;
uniform sampler2DArray uNormal;
uniform sampler2D uShadow;
uniform bool uNormalEnabled;
in vec4 vShadow;
uniform vec3 uCamera;
uniform vec4 uLightPositions[4];
uniform vec4 uLightColors[4];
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
  vec3 N=normalize(vNormal);
  vec3 geometricNormal=N;
  vec3 dp1=dFdx(vWorld),dp2=dFdy(vWorld);
  vec2 du1=dFdx(vUV),du2=dFdy(vUV);
  vec3 T=cross(dp2,N)*du1.x+cross(N,dp1)*du2.x;
  vec3 B=cross(dp2,N)*du1.y+cross(N,dp1)*du2.y;
  float inv=inversesqrt(max(max(dot(T,T),dot(B,B)),1.e-10));
  vec3 bump=texture(uNormal,vec3(vUV,vLayer)).rgb*2.-1.;
  if(uNormalEnabled) N=normalize(mat3(T*inv,B*inv,N)*bump);
  vec4 texel=texture(uAlbedo,vec3(vUV,vLayer));
  if(texel.a<(vLayer>=18.?.25:.035)) discard;
  vec3 base=pow(max(texel.rgb*vColor.rgb,vec3(0.)),vec3(2.2));
  vec3 viewDir=normalize(uCamera-vWorld);
  vec3 key=normalize(vec3(-.6,-.4,1.));
  float shadow=visibility(geometricNormal,key);
  vec3 lit=base*(vec3(.46,.48,.52)+vec3(1.35,1.22,1.08)*max(dot(N,key),0.)*shadow);
  lit+=vec3(.10,.09,.08)*pow(max(dot(N,normalize(key+viewDir)),0.),24.)*shadow;
  for(int i=0;i<4;i++){
    vec3 d=uLightPositions[i].xyz-vWorld;
    float dist=length(d);
    float a=max(0.,1.-dist/max(uLightPositions[i].w,.01));
    vec3 L=d/max(dist,.001);
    float diffuse=max(dot(N,L),0.);
    float spec=pow(max(dot(N,normalize(L+viewDir)),0.),20.);
    lit+=(base*diffuse+spec*.12)*uLightColors[i].rgb*uLightColors[i].w*a*a;
  }
  lit+=vColor.rgb*vColor.a;
  float fog=smoothstep(12.,23.,distance(vWorld.xy,uCamera.xy-vec2(12.,-12.)));
  lit=mix(lit,vec3(.13,.17,.13),fog*.20);
  if(vLayer>=18.) lit=mix(lit,base*(.77+.23*shadow),.55);
  if(vLayer>=9.&&vLayer<=11.) lit=mix(lit,base*.45,.18);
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

auto sphereVertices() -> std::vector<float>
{
  std::vector<float> data;
  constexpr int rings=8;
  constexpr int slices=12;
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

constexpr int textureSize=256;
constexpr int layers=72;
constexpr GLsizei shadowSize=2048;
constexpr auto depthSource=R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
in vec2 vUV;
flat in float vLayer;
uniform sampler2DArray uAlbedo;
void main(){if(vLayer>=18.&&texture(uAlbedo,vec3(vUV,vLayer)).a<.25) discard;}
)GLSL";

struct Atlas
{
  std::vector<std::uint8_t> pixels;
  std::size_t width{};
  std::size_t height{};
};

auto loadAtlas(const char* path) -> Atlas
{
  png_image image{};
  image.version=PNG_IMAGE_VERSION;
  if (png_image_begin_read_from_file(&image,path)==0)
  {
    std::cerr<<"Cannot read material atlas: "<<path<<'\n';
    return {};
  }
  image.format=PNG_FORMAT_RGBA;
  Atlas atlas{.pixels=std::vector<std::uint8_t>(PNG_IMAGE_SIZE(image)),
    .width=image.width,.height=image.height};
  if (png_image_finish_read(&image,nullptr,atlas.pixels.data(),0,nullptr)==0)
  {
    png_image_free(&image);
    return {};
  }
  png_image_free(&image);
  return atlas;
}

struct Region
{
  int x;
  int y;
  int width;
  int height;
  float bump;
};

auto byte(float value) -> std::uint8_t
{
  return static_cast<std::uint8_t>(std::clamp(value,0.0F,1.0F)*255.0F);
}

auto uploadLayer(const std::array<GLuint,2>& textures,int layer,const Atlas& atlas,
  const Region& region,const Atlas* authoredNormal=nullptr) -> bool
{
  if (region.x<0||region.y<0||region.width<=0||region.height<=0||
      static_cast<std::uint64_t>( region.x ) + static_cast<std::uint64_t>( region.width ) > atlas.width ||
      static_cast<std::uint64_t>( region.y ) + static_cast<std::uint64_t>( region.height ) > atlas.height )
  {
    std::cerr<<"Invalid material region for layer "<<layer<<'\n';
    return false;
  }
  constexpr auto pixelCount=static_cast<std::size_t>(textureSize)*static_cast<std::size_t>(textureSize);
  std::vector<std::uint8_t> albedo(pixelCount*4U);
  std::vector<std::uint8_t> normal(pixelCount*4U);
  std::vector<float> height(pixelCount);
  for (int y=0;y<textureSize;++y)
  {
    for (int x=0;x<textureSize;++x)
    {
      const auto sx=region.x+x*region.width/textureSize;
      const auto sy=region.y+(textureSize-1-y)*region.height/textureSize;
      const auto src=(static_cast<std::size_t>(sy)*atlas.width+static_cast<std::size_t>(sx))*4U;
      const auto dst=static_cast<std::size_t>(y)*static_cast<std::size_t>(textureSize)+static_cast<std::size_t>(x);
      for (std::size_t channel=0;channel<4U;++channel)
      {
        albedo[dst*4U+channel]=atlas.pixels[src+channel];
      }
      height[dst]=(.2126F*static_cast<float>(atlas.pixels[src])+
        .7152F*static_cast<float>(atlas.pixels[src+1U])+
        .0722F*static_cast<float>(atlas.pixels[src+2U]))/255.0F;
    }
  }
  const auto sample=[&height](int x,int y) -> float
  {
    return height[static_cast<std::size_t>((y+textureSize)%textureSize)*static_cast<std::size_t>(textureSize)+static_cast<std::size_t>((x+textureSize)%textureSize)];
  };
  if (authoredNormal!=nullptr)
  {
    if (authoredNormal->width!=static_cast<std::size_t>(textureSize)||
        authoredNormal->height!=static_cast<std::size_t>(textureSize))
    {
      return false;
    }
    for (int y=0;y<textureSize;++y)
    {
      for (int x=0;x<textureSize;++x)
      {
        const auto src=(static_cast<std::size_t>(textureSize-1-y)*static_cast<std::size_t>(textureSize)+static_cast<std::size_t>(x))*4U;
        const auto dst=(static_cast<std::size_t>(y)*static_cast<std::size_t>(textureSize)+static_cast<std::size_t>(x))*4U;
        for (std::size_t channel=0;channel<4U;++channel)
        {
          normal[dst+channel]=authoredNormal->pixels[src+channel];
        }
      }
    }
  }
  else
  {
    for (int y=0;y<textureSize;++y)
    {
      for (int x=0;x<textureSize;++x)
      {
        const auto n=glm::normalize(glm::vec3{(sample(x-2,y)-sample(x+2,y))*region.bump,
          (sample(x,y-2)-sample(x,y+2))*region.bump,1.0F});
        const auto dst=(static_cast<std::size_t>(y)*static_cast<std::size_t>(textureSize)+static_cast<std::size_t>(x))*4U;
        normal[dst]=byte(n.x*.5F+.5F);
        normal[dst+1U]=byte(n.y*.5F+.5F);
        normal[dst+2U]=byte(n.z*.5F+.5F);
        normal[dst+3U]=255;
      }
    }
  }
  const std::array data{albedo.data(),normal.data()};
  for (std::size_t i=0;i<textures.size();++i)
  {
    glActiveTexture(GL_TEXTURE0+static_cast<GLenum>(i));
    glBindTexture(GL_TEXTURE_2D_ARRAY,textures[i]);
    glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,layer,textureSize,textureSize,1,GL_RGBA,GL_UNSIGNED_BYTE,data[i]);
  }
  return glGetError()==GL_NO_ERROR;
}

auto makeTextures(const std::array<GLuint,2>& textures) -> bool
{
  for (std::size_t i=0;i<textures.size();++i)
  {
    glActiveTexture(GL_TEXTURE0+static_cast<GLenum>(i));
    glBindTexture(GL_TEXTURE_2D_ARRAY,textures[i]);
    glTexStorage3D(GL_TEXTURE_2D_ARRAY,9,GL_RGBA8,textureSize,textureSize,layers);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
  }
  {
    const auto wall=loadAtlas("/materials/wall-color.png");
    const auto normal=loadAtlas("/materials/wall-normal.png");
    if (!uploadLayer(textures,1,wall,{.x=0,.y=0,.width=256,.height=256,.bump=0},&normal))
    {
      return false;
    }
  }
  {
    const auto env=loadAtlas("/assets/iso/environment.png");
    const auto put=[&](int layer,const Region& region) -> bool {return uploadLayer(textures,layer,env,region);};
    if (!put(0,{.x=384,.y=128,.width=64,.height=64,.bump=1.5F})||
        !put(2,{.x=192,.y=128,.width=128,.height=128,.bump=2.2F})||
        !put(3,{.x=384,.y=128,.width=64,.height=64,.bump=1.4F})||
        !put(4,{.x=320,.y=128,.width=64,.height=64,.bump=.3F})||
        !put(5,{.x=0,.y=0,.width=192,.height=192,.bump=1.1F})||
        !put(6,{.x=192,.y=0,.width=128,.height=128,.bump=1.4F})||
        !put(7,{.x=464,.y=0,.width=560,.height=240,.bump=1.4F})||
        !put(8,{.x=320,.y=128,.width=64,.height=64,.bump=1.5F})||
        !put(13,{.x=464,.y=240,.width=560,.height=240,.bump=1.4F})||
        !put(14,{.x=0,.y=256,.width=168,.height=72,.bump=.8F})||
        !put(15,{.x=168,.y=256,.width=176,.height=96,.bump=.6F})||
        !put(16,{.x=0,.y=352,.width=192,.height=88,.bump=.8F})||
        !put(17,{.x=192,.y=352,.width=216,.height=72,.bump=.5F}))
    {
      return false;
    }
  }
  {
    const auto fx=loadAtlas("/assets/iso/effects.png");
    for (int i=0;i<3;++i)
    {
      if (!uploadLayer(textures,9+i,fx,{.x=256+i*64,.y=112,.width=64,.height=64,.bump=.6F}))
      {
        return false;
      }
    }
    if (!uploadLayer(textures,12,fx,{.x=448,.y=112,.width=64,.height=64,.bump=0})||
        !uploadLayer(textures,67,fx,{.x=0,.y=0,.width=232,.height=96,.bump=0}))
    {
      return false;
    }
    for (int i=0;i<4;++i)
    {
      if (!uploadLayer(textures,18+i,fx,{.x=i*64,.y=112,.width=64,.height=64,.bump=0}))
      {
        return false;
      }
    }
  }
  {
    const auto idle=loadAtlas("/assets/iso/player-idle.png");
    if (!uploadLayer(textures,22,idle,{.x=0,.y=0,.width=52,.height=52,.bump=0}))
    {
      return false;
    }
  }
  {
    const auto walk=loadAtlas("/assets/iso/player-walk.png");
    for (int i=0;i<8;++i)
    {
      const int row=i/4;
      if (!uploadLayer(textures,23+i,walk,{.x=(i%4)*52,.y=row*52,.width=52,.height=52,.bump=0}))
      {
        return false;
      }
    }
  }
  {
    const auto crowd=loadAtlas("/assets/iso/crowd.png");
    for (int variant=0;variant<4;++variant)
    {
      for (int frame=0;frame<9;++frame)
      {
        if (!uploadLayer(textures,31+variant*9+frame,crowd,{.x=frame*52,.y=variant*52,.width=52,.height=52,.bump=0}))
        {
          return false;
        }
      }
    }
  }
  {
    const auto trees=loadAtlas("/materials/trees.png");
    for (int i=0;i<4;++i)
    {
      if (!uploadLayer(textures,68+i,trees,{.x=i*256,.y=0,.width=256,.height=256,.bump=0}))
      {
        return false;
      }
    }
  }
  for (std::size_t i=0;i<textures.size();++i)
  {
    glActiveTexture(GL_TEXTURE0+static_cast<GLenum>(i));
    glBindTexture(GL_TEXTURE_2D_ARRAY,textures[i]);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
  }
  return glGetError()==GL_NO_ERROR;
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

auto OpenGLRenderer::initializeBatch(Batch& batch,const std::vector<float>& vertices) -> void
{
  batch.vertexCount=static_cast<GLsizei>(vertices.size()/8U);
  glGenVertexArrays(1,&batch.vao);
  glGenBuffers(1,&batch.vertices);
  glGenBuffers(1,&batch.instances);
  glBindVertexArray(batch.vao);
  glBindBuffer(GL_ARRAY_BUFFER,batch.vertices);
  glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertices.size()*sizeof(float)),vertices.data(),GL_STATIC_DRAW);
  constexpr GLsizei stride=8*static_cast<GLsizei>(sizeof(float));
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride,nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(3U*sizeof(float))); // NOLINT(performance-no-int-to-ptr) - OpenGL buffer byte offset
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<const void*>(6U*sizeof(float))); // NOLINT(performance-no-int-to-ptr) - OpenGL buffer byte offset
  glBindBuffer(GL_ARRAY_BUFFER,batch.instances);
  glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(60000U*sizeof(Instance)),nullptr,GL_STREAM_DRAW);
  constexpr std::array offsets{offsetof(Instance,position),offsetof(Instance,scale),
    offsetof(Instance,rotationMaterial),offsetof(Instance,color)};
  for (GLuint i=0;i<4;++i)
  {
    const auto location=i+3U;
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
  const auto count=std::min(instances.size(),std::size_t{60000});
  glBindVertexArray(batch.vao);
  glBindBuffer(GL_ARRAY_BUFFER,batch.instances);
  glBufferSubData(GL_ARRAY_BUFFER,0,static_cast<GLsizeiptr>(count*sizeof(Instance)),instances.data());
  glDrawArraysInstanced(GL_TRIANGLES,0,batch.vertexCount,static_cast<GLsizei>(count));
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
  m_normalEnabled=glGetUniformLocation(m_program,"uNormalEnabled");
  m_lightPositions=glGetUniformLocation(m_program,"uLightPositions[0]");
  m_lightColors=glGetUniformLocation(m_program,"uLightColors[0]");
  glUniform1i(glGetUniformLocation(m_program,"uAlbedo"),0);
  glUniform1i(glGetUniformLocation(m_program,"uNormal"),1);
  glGenTextures(static_cast<GLsizei>(m_textures.size()),m_textures.data());
  if (!makeTextures(m_textures))
  {
    return false;
  }
  initializeBatch(m_box,boxVertices());
  initializeBatch(m_sphere,sphereVertices());
  initializeBatch(m_quad,quadVertices());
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

auto OpenGLRenderer::prepareResources(std::span<const FrameID>) -> bool
{
  return true;
}

auto OpenGLRenderer::render(const RenderQueue& renderQueue) -> void
{
  const auto center=renderQueue.camera();
  const auto key=glm::normalize(glm::vec3{-.6F,-.4F,1.0F});
  const auto lightMatrix=glm::ortho(-15.0F,15.0F,-15.0F,15.0F,.1F,70.0F)*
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
  drawBatch(m_quad,renderQueue.cutouts());
  glDisable(GL_POLYGON_OFFSET_FILL);
  glBindFramebuffer(GL_FRAMEBUFFER,0);
  glViewport(0,0,1024,768);
  glClearColor(.035F,.044F,.06F,1.0F);
  glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  glUseProgram(m_program);
  glUniformMatrix4fv(m_lightMatrix,1,GL_FALSE,glm::value_ptr(lightMatrix));
  const auto eye=center+glm::vec3{12,-12,16};
  const auto matrix=glm::ortho(-10.8F,10.8F,-8.1F,8.1F,.1F,65.0F)*
    glm::lookAt(eye,center,glm::vec3{0,0,1});
  glUniformMatrix4fv(m_viewProjection,1,GL_FALSE,glm::value_ptr(matrix));
  glUniform3fv(m_camera,1,glm::value_ptr(eye));
  glUniform1i(m_normalEnabled,renderQueue.normalMapping()?1:0);
  std::array<glm::vec4,4> positions{};
  std::array<glm::vec4,4> colors{};
  for (std::size_t i=0;i<positions.size();++i)
  {
    positions[i]=renderQueue.lights()[i].positionRadius;
    colors[i]=renderQueue.lights()[i].colorStrength;
  }
  glUniform4fv(m_lightPositions,static_cast<GLsizei>(positions.size()),glm::value_ptr(positions.front()));
  glUniform4fv(m_lightColors,static_cast<GLsizei>(colors.size()),glm::value_ptr(colors.front()));
  drawBatch(m_box,renderQueue.boxes());
  drawBatch(m_sphere,renderQueue.spheres());
  drawBatch(m_quad,renderQueue.cutouts());
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  drawBatch(m_quad,renderQueue.quads());
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glBindVertexArray(0);
}

auto OpenGLRenderer::terminate() -> void
{
  for (const auto* batch : {&m_box,&m_sphere,&m_quad})
  {
    glDeleteVertexArrays(1,&batch->vao);
    glDeleteBuffers(1,&batch->vertices);
    glDeleteBuffers(1,&batch->instances);
  }
  glDeleteTextures(static_cast<GLsizei>(m_textures.size()),m_textures.data());
  glDeleteProgram(m_program);
  glDeleteProgram(m_depthProgram);
  glDeleteFramebuffers(1,&m_shadowFramebuffer);
  glDeleteTextures(1,&m_shadowTexture);
  m_box={};
  m_sphere={};
  m_quad={};
  m_depthProgram=0;
  m_shadowFramebuffer=0;
  m_shadowTexture=0;
  m_textures={};
  m_program=0;
}
} // namespace engine
