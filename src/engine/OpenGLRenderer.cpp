#include "engine/OpenGLRenderer.h"

#include <GLES3/gl3.h>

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
  vColor=iColor;
  gl_Position=uViewProjection*vec4(vWorld,1.);
})GLSL";
constexpr auto fragmentSource = R"GLSL(#version 300 es
precision highp float;
precision highp sampler2DArray;
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
flat in vec4 vColor;
flat in float vLayer;
uniform sampler2DArray uAlbedo;
uniform sampler2DArray uNormal;
uniform vec3 uCamera;
uniform vec4 uLightPositions[4];
uniform vec4 uLightColors[4];
out vec4 outColor;
void main(){
  vec3 N=normalize(vNormal);
  vec3 dp1=dFdx(vWorld),dp2=dFdy(vWorld);
  vec2 du1=dFdx(vUV),du2=dFdy(vUV);
  vec3 T=cross(dp2,N)*du1.x+cross(N,dp1)*du2.x;
  vec3 B=cross(dp2,N)*du1.y+cross(N,dp1)*du2.y;
  float inv=inversesqrt(max(max(dot(T,T),dot(B,B)),1.e-10));
  vec3 bump=texture(uNormal,vec3(vUV,vLayer)).rgb*2.-1.;
  N=normalize(mat3(T*inv,B*inv,N)*bump);
  vec3 base=texture(uAlbedo,vec3(vUV,vLayer)).rgb*vColor.rgb;
  vec3 viewDir=normalize(uCamera-vWorld);
  vec3 key=normalize(vec3(-.6,-.4,1.));
  vec3 lit=base*(vec3(.42,.46,.49)+vec3(.83,.79,.64)*max(dot(N,key),0.));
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
  outColor=vec4(clamp(lit,0.,1.),1.);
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

constexpr int textureSize=128;
constexpr int layers=7;

auto heightAt(int x,int y,int layer) -> float
{
  x=(x+textureSize)%textureSize;
  y=(y+textureSize)%textureSize;
  const auto seed=static_cast<std::uint32_t>(x)*73856093U ^ static_cast<std::uint32_t>(y)*19349663U ^ static_cast<std::uint32_t>(layer)*83492791U;
  const auto grain=static_cast<float>((seed^(seed>>13U))&255U)/255.0F;
  const auto fx=static_cast<float>(x);
  const auto fy=static_cast<float>(y);
  if (layer==0)
  {
    const auto edge=std::min({x,y,textureSize-1-x,textureSize-1-y});
    return edge<2 ? .05F : .50F+.07F*std::sin(fx*.28F+fy*.18F)+grain*.08F;
  }
  if (layer==1)
  {
    const int row=y/16;
    const int seam=(x+(row%2)*16)%32;
    return y%16<2 || seam<2 ? .08F : .60F+.13F*grain+.05F*std::sin(fx*.5F);
  }
  if (layer==2)
  {
    return x%16<2 ? .12F : .42F+.12F*std::sin(fx*1.6F+std::sin(fy*.13F))+.04F*grain;
  }
  if (layer==3)
  {
    return .55F+.06F*grain+.035F*std::sin(fy*2.0F);
  }
  if (layer==5)
  {
    return .42F+.12F*std::sin(fx*.63F+fy*.49F)+.07F*std::sin(fx*1.9F-fy*2.1F)+.22F*grain;
  }
  if (layer==6)
  {
    return .48F+.09F*std::sin(fx*.21F+fy*.18F)+.15F*grain;
  }
  return .5F+.035F*grain;
}

auto byte(float value) -> std::uint8_t
{
  return static_cast<std::uint8_t>(std::clamp(value,0.0F,1.0F)*255.0F);
}

auto makeTextures(const std::array<GLuint,2>& textures) -> void
{
  constexpr std::array base{glm::vec3{.49F,.51F,.54F},glm::vec3{.61F,.58F,.53F},
    glm::vec3{.62F,.43F,.25F},glm::vec3{.78F,.81F,.82F},glm::vec3{.88F,.88F,.88F},glm::vec3{.36F,.48F,.25F},glm::vec3{.55F,.46F,.32F}};
  std::vector<std::uint8_t> albedo;
  std::vector<std::uint8_t> normals;
  for (int layer=0;layer<layers;++layer)
  {
    for (int y=0;y<textureSize;++y)
    {
      for (int x=0;x<textureSize;++x)
      {
        const auto h=heightAt(x,y,layer);
        const auto color=base[static_cast<std::size_t>(layer)]*(.48F+h*.83F);
        const auto n=glm::normalize(glm::vec3{(heightAt(x-1,y,layer)-heightAt(x+1,y,layer))*1.65F,
          (heightAt(x,y-1,layer)-heightAt(x,y+1,layer))*1.65F,1.0F});
        albedo.insert(albedo.end(),{byte(color.r),byte(color.g),byte(color.b),255});
        normals.insert(normals.end(),{byte(n.x*.5F+.5F),byte(n.y*.5F+.5F),byte(n.z*.5F+.5F),255});
      }
    }
  }
  const std::array data{albedo.data(),normals.data()};
  for (std::size_t i=0;i<textures.size();++i)
  {
    glActiveTexture(GL_TEXTURE0+static_cast<GLenum>(i));
    glBindTexture(GL_TEXTURE_2D_ARRAY,textures[i]);
    glTexStorage3D(GL_TEXTURE_2D_ARRAY,8,GL_RGBA8,textureSize,textureSize,layers);
    glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,0,textureSize,textureSize,layers,GL_RGBA,GL_UNSIGNED_BYTE,data[i]);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
  }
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
  m_lightPositions=glGetUniformLocation(m_program,"uLightPositions[0]");
  m_lightColors=glGetUniformLocation(m_program,"uLightColors[0]");
  glUniform1i(glGetUniformLocation(m_program,"uAlbedo"),0);
  glUniform1i(glGetUniformLocation(m_program,"uNormal"),1);
  glGenTextures(static_cast<GLsizei>(m_textures.size()),m_textures.data());
  makeTextures(m_textures);
  initializeBatch(m_box,boxVertices());
  initializeBatch(m_sphere,sphereVertices());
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
  glClearColor(.035F,.044F,.06F,1.0F);
  glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  glUseProgram(m_program);
  const auto center=renderQueue.camera();
  const auto eye=center+glm::vec3{12,-12,16};
  const auto matrix=glm::ortho(-10.8F,10.8F,-8.1F,8.1F,.1F,65.0F)*
    glm::lookAt(eye,center,glm::vec3{0,0,1});
  glUniformMatrix4fv(m_viewProjection,1,GL_FALSE,glm::value_ptr(matrix));
  glUniform3fv(m_camera,1,glm::value_ptr(eye));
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
  glBindVertexArray(0);
}

auto OpenGLRenderer::terminate() -> void
{
  for (const auto* batch : {&m_box,&m_sphere})
  {
    glDeleteVertexArrays(1,&batch->vao);
    glDeleteBuffers(1,&batch->vertices);
    glDeleteBuffers(1,&batch->instances);
  }
  glDeleteTextures(static_cast<GLsizei>(m_textures.size()),m_textures.data());
  glDeleteProgram(m_program);
  m_box={};
  m_sphere={};
  m_textures={};
  m_program=0;
}
} // namespace engine
