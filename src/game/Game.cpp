#include "game/Game.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

#include <glm/geometric.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>

#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/RenderQueue.h"

extern "C" auto recordIsoState(float x,float y,int destroyed,int particles,float length,int attacks,int remaining,int active) -> void;

namespace game
{
namespace
{
constexpr float pi=std::numbers::pi_v<float>;
constexpr float attackDuration=.78F;
constexpr float restAngle=0.0F;
constexpr std::size_t particleLimit=20000;

auto direction(float angle) -> glm::vec2
{
  return {std::cos(angle),std::sin(angle)};
}

auto turn(float from,float to,float maxStep) -> float
{
  return from+std::clamp(std::remainder(to-from,2.0F*pi),-maxStep,maxStep);
}

auto shape(engine::RenderQueue& queue,engine::Mesh mesh,glm::vec3 position,glm::vec3 scale,
  glm::vec4 rotationMaterial,glm::vec4 color) -> void
{
  queue.add(mesh,{.position=position,.scale=scale,.rotationMaterial=rotationMaterial,.color=color});
}

auto box(engine::RenderQueue& queue,glm::vec3 position,glm::vec3 scale,glm::vec4 material,glm::vec4 color) -> void
{
  shape(queue,engine::Mesh::Box,position,scale,material,color);
}

auto oval(engine::RenderQueue& queue,glm::vec3 position,glm::vec3 scale,glm::vec4 material,glm::vec4 color) -> void
{
  shape(queue,engine::Mesh::Sphere,position,scale,material,color);
}

auto actor(engine::RenderQueue& queue,glm::vec2 position,float angle,float phase,float sawAngle,float sawLength,float sawHeight,float deploy,bool cutting) -> void
{
  const auto forward=direction(angle);
  const glm::vec2 right{-forward.y,forward.x};
  const auto point=[&](float f,float r,float z) -> glm::vec3
  {
    return {position+forward*f+right*r,z};
  };
  const float bob=std::sin(phase*2.0F)*.035F;
  const glm::vec4 coat{.52F,.59F,.48F,0};
  const glm::vec4 dark{.23F,.28F,.29F,0};
  const glm::vec4 skin{.91F,.68F,.49F,0};
  const glm::vec4 steel{.73F,.78F,.82F,0};
  oval(queue,point(0,0,.91F+bob),{.56F,.67F,.77F},{angle,0,0,4},coat);
  oval(queue,point(.10F,0,1.49F+bob),{.45F,.46F,.48F},{angle,0,0,4},skin);
  oval(queue,point(.06F,0,1.63F+bob),{.51F,.52F,.32F},{angle,0,0,3},{.35F,.39F,.38F,0});
  oval(queue,point(.28F,0,1.48F+bob),{.12F,.39F,.14F},{angle,0,0,3},{.20F,.29F,.31F,0});
  oval(queue,point(-.19F,0,1.02F+bob),{.26F,.48F,.48F},{angle,0,0,3},dark);
  for (const int i : {-1,1})
  {
    const auto side=static_cast<float>(i);
    const auto swing=std::sin(phase)*side*.24F;
    oval(queue,point(swing*.45F,side*.17F,.43F),{.24F,.27F,.67F},{angle,swing,0,4},dark);
    oval(queue,point(swing+.08F,side*.17F,.13F),{.40F,.28F,.25F},{angle,0,0,3},dark);
    oval(queue,point(.14F,side*.36F,1.12F+bob),{.28F,.29F,.47F},{angle,-.40F,0,4},coat);
  }
  if (deploy<.05F)
  {
    const auto back=point(-.38F,0,1.10F+bob);
    box(queue,back,{.42F,.46F,.48F},{angle,0,0,3},{.62F,.22F,.08F,0});
    const auto blade=std::min(sawLength,.93F);
    box(queue,back+glm::vec3{0,0,.24F+blade*.5F},{blade,.29F,.12F},
      {angle,-pi*.5F,0,3},steel);
    return;
  }
  sawLength=std::lerp(std::min(sawLength,.93F),sawLength,deploy);
  const auto sawDir=direction(sawAngle);
  const glm::vec2 sawRight{-sawDir.y,sawDir.x};
  const auto sawPoint=[&](float f,float r,float z) -> glm::vec3
  {
    return {position+sawDir*f+sawRight*r,z+bob+sawHeight-.98F};
  };
  for (const int i : {-1,1})
  {
    const auto side=static_cast<float>(i);
    const auto start=point(.15F,side*.33F,1.08F+bob);
    const auto end=sawPoint(.58F,side*.16F,.98F);
    const auto delta=end-start;
    const auto horizontal=glm::length(glm::vec2{delta.x,delta.y});
    oval(queue,(start+end)*.5F,{glm::length(delta)+.16F,.21F,.21F},
      {std::atan2(delta.y,delta.x),-std::atan2(delta.z,horizontal),0,4},coat);
    oval(queue,end,{.21F,.20F,.20F},{sawAngle,0,0,4},skin);
  }
  box(queue,sawPoint(.61F,0,.98F),{.64F,.47F,.45F},{sawAngle,0,0,3},{1.0F,.36F,.08F,0});
  oval(queue,sawPoint(.40F,0,1.19F),{.32F,.34F,.15F},{sawAngle,0,0,3},dark);
  box(queue,sawPoint(.91F+sawLength*.5F,0,.98F),{sawLength,.31F,.15F},
    {sawAngle,0,0,3},steel);
  oval(queue,sawPoint(.91F+sawLength,0,.98F),{.31F,.31F,.15F},{sawAngle,0,0,3},steel);
  const auto teeth=static_cast<int>(sawLength/.14F);
  for (int i=0;i<teeth;++i)
  {
    const float f=.94F+static_cast<float>(i)*.14F+std::fmod(cutting?phase*.1F:0.0F,.12F);
    for (const float side : {-.17F,.17F})
    {
      box(queue,sawPoint(f,side,.98F),{.12F,.10F,.19F},{sawAngle,0,0,3},{.85F,.87F,.89F,0});
    }
  }
}
} // namespace

auto Game::random() -> float
{
  m_seed^=m_seed<<13U;
  m_seed^=m_seed>>17U;
  m_seed^=m_seed<<5U;
  return static_cast<float>(m_seed>>8U)/16777216.0F;
}

auto Game::reset() -> void
{
  m_blocks.clear();
  m_particles.clear();
  m_particles.reserve(particleLimit);
  m_position={-2,0};
  m_previous=m_position;
  m_facing=0;
  m_previousFacing=0;
  m_sawAngle=restAngle;
  m_previousSawAngle=m_sawAngle;
  m_sawHeight=.63F;
  m_previousSawHeight=m_sawHeight;
  m_attackTime=-1.0F;
  m_deploy=0;
  m_previousDeploy=0;
  m_attacks=0;
  m_time=0;
  m_walk=0;
  m_previousWalk=0;
  m_sawLength=1.8F;
  m_destroyed=0;
  m_seed=725719U;
  m_cutting=false;
  m_enemies.clear();
  for (const auto& pos : {glm::vec2{-1.1F,1.1F},glm::vec2{-5.5F,-3.0F},
    glm::vec2{3.0F,-2.5F},glm::vec2{6.5F,5.0F},glm::vec2{-7.0F,5.5F},
    glm::vec2{4.0F,7.0F},glm::vec2{-8.0F,-5.0F},glm::vec2{8.0F,-7.0F}})
  {
    m_enemies.push_back({.position=pos,.previous=pos});
  }
  m_remaining=static_cast<int>(m_enemies.size());
  for (int i=-5;i<=5;++i)
  {
    const auto y=static_cast<float>(i)*.65F;
    for (int row=0;row<4;++row)
    {
      const auto z=.29F+static_cast<float>(row)*.58F;
      m_blocks.push_back({.position={1.0F,y,z},.scale={.48F,.65F,.58F}});
      m_blocks.push_back({.position={7.5F,y,z},.scale={.48F,.65F,.58F}});
    }
  }
  for (int i=0;i<10;++i)
  {
    const auto x=1.325F+static_cast<float>(i)*.65F;
    for (int row=0;row<4;++row)
    {
      const auto z=.29F+static_cast<float>(row)*.58F;
      m_blocks.push_back({.position={x,3.575F,z},.scale={.65F,.48F,.58F}});
      if (i<4||i>5)
      {
        m_blocks.push_back({.position={x,-3.575F,z},.scale={.65F,.48F,.58F}});
      }
    }
  }
}

auto Game::initialize(engine::Engine& engine) -> void
{
  m_engine=&engine;
  reset();
}

auto Game::burst(glm::vec3 position,int count,bool sparks,bool blood) -> void
{
  for (int i=0;i<count && m_particles.size()<particleLimit;++i)
  {
    const auto angle=random()*2.0F*pi;
    const auto speed=1.0F+random()*(sparks?8.0F:4.0F);
    const auto d=direction(angle);
    const auto size=sparks?.025F+random()*.065F:.07F+random()*.17F;
    m_particles.push_back({.position=position,.previous=position,.velocity={d*speed,1.0F+random()*5.0F},
      .lifetime=.45F+random()*(sparks?.7F:1.6F),.size=size,.spin=random()*7.0F,.spark=sparks,.blood=blood});
  }
}

auto Game::blocked(glm::vec2 position) const -> bool
{
  if (std::abs(position.x)>10.0F||std::abs(position.y)>10.0F)
  {
    return true;
  }
  return std::ranges::any_of(m_blocks,[position](const Block& block) -> bool
  {
    return block.alive&&block.position.z<1.10F&&
      std::abs(position.x-block.position.x)<block.scale.x*.5F+.28F&&
      std::abs(position.y-block.position.y)<block.scale.y*.5F+.28F;
  });
}

auto Game::cut(float angle) -> void
{
  const auto d=direction(angle);
  bool removed=false;
  const auto end=m_position+d*(.9F+m_sawLength);
  const auto start=m_position+d*.45F;
  const auto segment=end-start;
  for (auto& enemy : m_enemies)
  {
    if (!enemy.alive)
    {
      continue;
    }
    const auto t=std::clamp(glm::dot(enemy.position-start,segment)/glm::dot(segment,segment),0.0F,1.0F);
    if (glm::length(enemy.position-start-segment*t)<.48F)
    {
      enemy.alive=false;
      --m_remaining;
      burst({enemy.position,.9F},180,false,true);
    }
  }
  for (auto& block : m_blocks)
  {
    if (!block.alive||std::abs(block.position.z-.98F)>.78F)
    {
      continue;
    }
    const auto p=glm::vec2{block.position.x,block.position.y};
    const auto t=std::clamp(glm::dot(p-start,segment)/glm::dot(segment,segment),0.0F,1.0F);
    if (glm::length(p-start-segment*t)<.46F)
    {
      block.alive=false;
      removed=true;
      ++m_destroyed;
      burst(block.position,45,false);
      burst(block.position,90,true);
    }
  }
  if (!removed)
  {
    return;
  }
  // Unsupported upper blocks break after the lower masonry has been removed.
  for (auto& block : m_blocks)
  {
    if (!block.alive||block.position.z<1.45F)
    {
      continue;
    }
    const auto supported=std::ranges::any_of(m_blocks,[&block](const Block& other) -> bool
    {
      return other.alive&&std::abs(other.position.x-block.position.x)<.01F&&
        std::abs(other.position.y-block.position.y)<.01F&&
        std::abs(other.position.z-block.position.z+.58F)<.02F;
    });
    if (!supported)
    {
      block.alive=false;
      ++m_destroyed;
      burst(block.position,55,false);
    }
  }
}

auto Game::update(double deltaTime,engine::EventQueue& events) -> void
{
  using engine::Key;
  engine::Event event{};
  while (events.pop(event))
  {
    if (event.key==Key::Escape&&event.pressed)
    {
      m_engine->terminate();
    }
    else if (event.key==Key::ReleaseAll)
    {
      m_pressed.clear();
    }
    else if (event.pressed)
    {
      m_pressed.insert(event.key);
      if (event.key==Key::Space && m_attackTime<0.0F)
      {
        m_attackTime=0.0F;
        ++m_attacks;
      }
      if (event.key==Key::R)
      {
        reset();
      }
      if (event.key==Key::B)
      {
        burst({m_position,.9F},5000,true);
        burst({m_position,.6F},2000,false);
      }
    }
    else
    {
      m_pressed.erase(event.key);
    }
  }

  const auto dt=static_cast<float>(deltaTime);
  m_previous=m_position;
  m_previousFacing=m_facing;
  m_previousSawAngle=m_sawAngle;
  m_previousSawHeight=m_sawHeight;
  m_previousDeploy=m_deploy;
  m_previousWalk=m_walk;
  m_time+=dt;
  const auto held=[this](Key key,Key alternate) -> float
  {
    return m_pressed.contains(key)||m_pressed.contains(alternate)?1.0F:0.0F;
  };
  const auto horizontal=held(Key::Right,Key::D)-held(Key::Left,Key::A);
  const auto vertical=held(Key::Up,Key::W)-held(Key::Down,Key::S);
  glm::vec2 movement{horizontal,vertical};
  if (glm::dot(movement,movement)>.01F)
  {
    movement=glm::normalize(movement);
    m_facing=turn(m_facing,std::atan2(movement.y,movement.x),dt*12.0F);
    const auto step=movement*dt*5.7F;
    if (!blocked(m_position+glm::vec2{step.x,0}))
    {
      m_position.x+=step.x;
    }
    if (!blocked(m_position+glm::vec2{0,step.y}))
    {
      m_position.y+=step.y;
    }
    m_walk+=dt*14.0F;
  }
  else
  {
    m_walk=turn(m_walk,0.0F,dt*10.0F);
  }
  m_sawLength=std::clamp(m_sawLength+dt*2.0F*(static_cast<float>(m_pressed.contains(Key::E))-
    static_cast<float>(m_pressed.contains(Key::Q))),.6F,3.8F);
  m_cutting=false;
  float angle=restAngle;
  float height=.63F;
  m_deploy=0.0F;
  if (m_attackTime>=0.0F)
  {
    m_attackTime+=dt;
    const auto t=std::min(m_attackTime/attackDuration,1.0F);
    const auto smooth=[](float v) -> float
    {
      return v*v*(3.0F-2.0F*v);
    };
    m_deploy=std::min({t/.22F,(1.0F-t)/.18F,1.0F});
    if (t<.30F)
    {
      angle=std::lerp(restAngle,1.75F,smooth(t/.30F));
    }
    else if (t<.75F)
    {
      angle=std::lerp(1.75F,-1.75F,smooth((t-.30F)/.45F));
      m_cutting=true;
    }
    else
    {
      angle=std::lerp(-1.75F,restAngle,smooth((t-.75F)/.25F));
    }
    height=std::lerp(.63F,1.02F,std::sin(t*pi));
    if (t>=1.0F)
    {
      m_attackTime=-1.0F;
    }
  }
  m_sawAngle=turn(m_sawAngle,m_facing+angle,dt*40.0F);
  m_sawHeight=height;
  if (m_cutting)
  {
    for (int i=1;i<=4;++i)
    {
      cut(std::lerp(m_previousSawAngle,m_sawAngle,static_cast<float>(i)*.25F));
    }
  }
  for (auto& enemy : m_enemies)
  {
    enemy.previous=enemy.position;
    if (!enemy.alive)
    {
      continue;
    }
    const auto delta=m_position-enemy.position;
    const auto distance=glm::length(delta);
    if (distance>.85F&&distance<7.0F)
    {
      const auto step=delta*(dt*.85F/distance);
      enemy.facing=std::atan2(delta.y,delta.x);
      if (!blocked(enemy.position+glm::vec2{step.x,0}))
      {
        enemy.position.x+=step.x;
      }
      if (!blocked(enemy.position+glm::vec2{0,step.y}))
      {
        enemy.position.y+=step.y;
      }
    }
  }
  for (auto& p : m_particles)
  {
    p.previous=p.position;
    p.lifetime-=dt;
    p.velocity.z-=dt*10.0F;
    p.position+=p.velocity*dt;
    if (p.position.z<p.size*.5F)
    {
      p.position.z=p.size*.5F;
      p.velocity.z=std::abs(p.velocity.z)*.30F;
      p.velocity.x*=.75F;
      p.velocity.y*=.75F;
    }
    p.spin+=dt*7.0F;
  }
  std::erase_if(m_particles,[](const Particle& p) -> bool {return p.lifetime<=0;});
  if (++m_reportTicks>=5)
  {
    m_reportTicks=0;
    recordIsoState(m_position.x,m_position.y,m_destroyed,static_cast<int>(m_particles.size()),m_sawLength,m_attacks,m_remaining,static_cast<int>(m_attackTime>=0.0F));
  }
}

auto Game::draw(engine::RenderQueue& queue) -> void
{
  const auto alpha=queue.alpha();
  const auto p=m_previous+(m_position-m_previous)*alpha;
  const auto facing=std::lerp(m_previousFacing,m_facing,alpha);
  const auto saw=std::lerp(m_previousSawAngle,m_sawAngle,alpha);
  const auto phase=std::lerp(m_previousWalk,m_walk,alpha);
  queue.setCamera({p,0.6F});
  // Grass and worn tracks, using the same two instanced batches.
  for (int y=-12;y<=12;++y)
  {
    for (int x=-12;x<=12;++x)
    {
      const auto fx=static_cast<float>(x);
      const auto fy=static_cast<float>(y);
      const auto tint=.82F+static_cast<float>((x*x+3*y*y+2*x*y)%9)*.025F;
      const bool path=std::abs(y+5)<=1 || (x>=1&&x<=7&&y>=-3&&y<=3);
      box(queue,{fx,fy,-.13F},{1.0F,1.0F,.24F},{0,0,0,path?6.0F:5.0F},{tint,tint,tint,0});
    }
  }
  // Roof becomes hidden when the player enters the house footprint.
  if (!(p.x>1.0F&&p.x<7.5F&&std::abs(p.y)<3.575F))
  {
    for (const float side : {-1.0F,1.0F})
    {
      box(queue,{4.25F,side*1.95F,3.18F},{7.25F,4.35F,.18F},{0,0,-side*.37F,2},{.50F,.36F,.30F,0});
    }
  }
  for (const auto& block : m_blocks)
  {
    if (block.alive)
    {
      const auto shade=.83F+.12F*std::sin(block.position.x*3.0F+block.position.y*5.0F+block.position.z);
      box(queue,block.position,block.scale,{0,0,0,1},{shade,shade,shade,0});
    }
  }

  for (const auto& pos : {glm::vec2{-8.5F,3.0F},glm::vec2{-6.0F,7.0F},glm::vec2{-.5F,8.0F},
    glm::vec2{9.5F,5.0F},glm::vec2{8.5F,-8.5F},glm::vec2{-8.5F,-8.0F}})
  {
    oval(queue,{pos,.02F},{2.5F,2.0F,.035F},{0,0,0,5},{.38F,.42F,.30F,0});
    box(queue,{pos,1.25F},{.42F,.42F,2.5F},{0,0,0,2},{.60F,.48F,.35F,0});
    oval(queue,{pos,2.85F},{2.25F,2.1F,2.5F},{0,0,0,5},{.55F,.77F,.43F,0});
    oval(queue,{pos.x+.6F,pos.y-.3F,3.45F},{1.8F,1.6F,1.7F},{0,0,0,5},{.66F,.81F,.49F,0});
  }
  for (const auto& pos : {glm::vec2{3.5F,5.2F},glm::vec2{-4.8F,-6.5F},glm::vec2{5.0F,-2.5F}})
  {
    box(queue,{pos,.32F},{1.0F,.72F,.64F},{.12F,0,0,2},{.94F,.90F,.85F,0});
    box(queue,{pos,.67F},{1.04F,.74F,.12F},{.12F,0,0,2},{.95F,.92F,.86F,0});
    for (const float x : {-.35F,.35F})
    {
      box(queue,{pos.x+x,pos.y,.37F},{.09F,.77F,.75F},{.12F,0,0,3},{.52F,.51F,.43F,0});
    }
    oval(queue,{pos.x,pos.y-.39F,.53F},{.16F,.09F,.17F},{0,0,0,3},{1,.67F,.15F,.18F});
  }
  oval(queue,{p,.015F},{.75F,.75F,.035F},{0,0,0,4},{.10F,.10F,.11F,0});
  actor(queue,p,facing,phase,saw,m_sawLength,std::lerp(m_previousSawHeight,m_sawHeight,alpha),std::lerp(m_previousDeploy,m_deploy,alpha),m_cutting);
  for (const auto& enemy : m_enemies)
  {
    const auto ep=enemy.previous+(enemy.position-enemy.previous)*alpha;
    if (!enemy.alive)
    {
      oval(queue,{ep,.025F},{1.10F,.85F,.035F},{0,0,0,4},{.34F,.018F,.015F,0});
      continue;
    }
    const auto d=direction(enemy.facing);
    const glm::vec2 side{-d.y,d.x};
    const auto sway=std::sin(m_time*8.0F+ep.x)*.18F;
    oval(queue,{ep,.02F},{.70F,.70F,.035F},{0,0,0,4},{.11F,.12F,.09F,0});
    oval(queue,{ep,.88F},{.48F,.62F,.70F},{enemy.facing,0,0,4},{.30F,.26F,.19F,0});
    oval(queue,{ep+d*.07F,1.42F},{.38F,.42F,.44F},{enemy.facing,0,0,4},{.58F,.64F,.45F,0});
    for (const float sign : {-1.0F,1.0F})
    {
      oval(queue,{ep+side*(sign*.18F)+d*(sign*sway),.38F},{.23F,.24F,.68F},
        {enemy.facing,sign*sway,0,4},{.23F,.21F,.19F,0});
      oval(queue,{ep+side*(sign*.34F)+d*.17F,1.04F},{.60F,.18F,.20F},
        {enemy.facing,-.15F,0,4},{.55F,.58F,.39F,0});
    }
  }
  for (const auto& part : m_particles)
  {
    const auto pos=part.previous+(part.position-part.previous)*alpha;
    const float size=part.size;
    if (part.blood)
    {
      box(queue,pos,{size*.70F,size*.45F,size*.45F},{part.spin,0,0,4},{.58F,.025F,.018F,0});
    }
    else if (part.spark)
    {
      box(queue,pos,{size*2.7F,size,size},{part.spin,part.spin*.6F,0,4},{1,.47F,.08F,1.3F});
    }
    else
    {
      box(queue,pos,{size,size*.7F,size*.9F},{part.spin,part.spin*.8F,part.spin*.5F,1},{.90F,.81F,.67F,0});
    }
  }
  auto& lights=queue.lights();
  lights[0]={.positionRadius={p.x,p.y,2.8F,6.0F},.colorStrength={.86F,.90F,.76F,.48F}};
  lights[1]={.positionRadius={-5.7F,2.8F,2.2F,7.0F},.colorStrength={1.0F,.77F,.48F,.7F}};
  lights[2]={.positionRadius={5.7F,-6.1F,2.2F,7.0F},.colorStrength={1.0F,.77F,.48F,.5F}};
  const auto tip=p+direction(saw)*(1.0F+m_sawLength);
  lights[3]={.positionRadius={tip.x,tip.y,1.0F,3.1F},.colorStrength={1.0F,.36F,.06F,m_cutting?2.4F:0.0F}};
}

auto Game::terminate() -> void
{
  m_pressed.clear();
  m_engine=nullptr;
}
} // namespace game
