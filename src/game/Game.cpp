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

constexpr std::size_t particleLimit=20000;
constexpr std::size_t bloodMarkLimit=9000;
constexpr float wallHeight=2.8F;
constexpr float wallThickness=.34F;
constexpr float wallCell=.25F;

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

// The same transparent artwork can be placed independently on any flat floor.
auto drawSurfaceDetails( engine::RenderQueue& queue ) -> void
{
  struct SurfaceDetail
  {
    glm::vec2 position;
    glm::vec2 size;
    float angle;
    float material;
  };
  constexpr float leaves = 30.0F;
  constexpr float gravel = 31.0F;
  constexpr float dirt = 32.0F;
  constexpr float scuffs = 33.0F;
  const std::array details{
    SurfaceDetail{ .position = {-5.6F, -2.0F}, .size = {3.8F, 2.5F}, .angle = .3F, .material = leaves },
    SurfaceDetail{ .position = {-3.4F, 3.8F}, .size = {3.0F, 2.0F}, .angle = -.7F, .material = leaves },
    SurfaceDetail{ .position = {-8.8F, 3.6F}, .size = {4.0F, 3.0F}, .angle = 1.1F, .material = leaves },
    SurfaceDetail{ .position = {-6.1F, 6.7F}, .size = {3.2F, 2.5F}, .angle = -.3F, .material = leaves },
    SurfaceDetail{ .position = {-.4F, 7.7F}, .size = {3.3F, 2.3F}, .angle = .6F, .material = leaves },
    SurfaceDetail{ .position = {15.1F, 5.3F}, .size = {3.6F, 2.9F}, .angle = 1.8F, .material = leaves },
    SurfaceDetail{ .position = {8.4F, -8.7F}, .size = {3.2F, 2.1F}, .angle = -.2F, .material = leaves },
    SurfaceDetail{ .position = {-9.0F, -8.5F}, .size = {3.1F, 2.1F}, .angle = .8F, .material = leaves },
    SurfaceDetail{ .position = {-.1F, -3.4F}, .size = {2.3F, 1.4F}, .angle = .5F, .material = gravel },
    SurfaceDetail{ .position = {-2.6F, -6.5F}, .size = {3.0F, 1.5F}, .angle = -.2F, .material = gravel },
    SurfaceDetail{ .position = {6.1F, -7.0F}, .size = {2.8F, 1.3F}, .angle = .1F, .material = gravel },
    SurfaceDetail{ .position = {11.7F, -7.6F}, .size = {3.1F, 1.6F}, .angle = .8F, .material = gravel },
    SurfaceDetail{ .position = {-10.0F, -3.2F}, .size = {2.6F, 1.5F}, .angle = 1.7F, .material = gravel },
    SurfaceDetail{ .position = {-1.0F, 2.6F}, .size = {4.6F, 2.8F}, .angle = .7F, .material = dirt },
    SurfaceDetail{ .position = {-5.8F, -5.3F}, .size = {4.0F, 2.9F}, .angle = .4F, .material = dirt },
    SurfaceDetail{ .position = {-.5F, -5.2F}, .size = {3.0F, 2.0F}, .angle = -.1F, .material = dirt },
    SurfaceDetail{ .position = {7.0F, -5.4F}, .size = {1.8F, 1.1F}, .angle = .4F, .material = dirt },
    SurfaceDetail{ .position = {7.2F, -3.8F}, .size = {2.1F, 1.4F}, .angle = 1.3F, .material = scuffs },
    SurfaceDetail{ .position = {4.8F, -1.9F}, .size = {2.5F, 1.4F}, .angle = .1F, .material = scuffs },
    SurfaceDetail{ .position = {10.5F, -1.1F}, .size = {2.1F, 1.2F}, .angle = .2F, .material = scuffs },
    SurfaceDetail{ .position = {3.7F, 2.0F}, .size = {2.4F, 1.6F}, .angle = .9F, .material = scuffs },
    SurfaceDetail{ .position = {9.7F, 4.2F}, .size = {2.0F, 1.2F}, .angle = -.1F, .material = scuffs },
    SurfaceDetail{ .position = {5.4F, 5.0F}, .size = {2.7F, 1.5F}, .angle = .8F, .material = dirt }
  };
  for ( const auto& detail : details )
  {
    shape( queue, engine::Mesh::Quad, {detail.position, .018F},
           {detail.size, 1.0F}, {detail.angle, 0.0F, 0.0F, detail.material},
           {1.0F, 1.0F, 1.0F, 0.0F} );
  }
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
  const glm::vec4 coat{.86F,.90F,.77F,0};
  const glm::vec4 dark{.48F,.54F,.56F,0};
  const glm::vec4 skin{.91F,.68F,.49F,0};
  const glm::vec4 steel{.73F,.78F,.82F,0};
  oval(queue,point(0,0,.91F+bob),{.56F,.67F,.77F},{angle,0,0,4},coat);
  oval(queue,point(.10F,0,1.49F+bob),{.45F,.46F,.48F},{angle,0,0,17},skin);
  oval(queue,point(.06F,0,1.63F+bob),{.51F,.52F,.32F},{angle,0,0,3},{.35F,.39F,.38F,0});
  oval(queue,point(.28F,0,1.48F+bob),{.12F,.39F,.14F},{angle,0,0,3},{.20F,.29F,.31F,0});
  box(queue,point(.25F,0,1.10F+bob),{.13F,.52F,.46F},{angle,0,0,4},{.68F,.73F,.55F,0});
  box(queue,point(0,0,.69F+bob),{.53F,.65F,.12F},{angle,0,0,3},{.45F,.41F,.32F,0});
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
    box(queue,back,{.42F,.46F,.48F},{angle,0,0,13},{1.0F,.62F,.26F,0});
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
    oval(queue,end,{.21F,.20F,.20F},{sawAngle,0,0,17},skin);
  }
  box(queue,sawPoint(.61F,0,.98F),{.64F,.47F,.45F},{sawAngle,0,0,13},{1.0F,.70F,.30F,0});
  box(queue,sawPoint(.58F,0,1.24F),{.46F,.36F,.07F},{sawAngle,0,0,3},{.28F,.29F,.27F,0});
  for (const float side : {-.245F,.245F})
  {
    box(queue,sawPoint(.59F,side,1.03F),{.35F,.035F,.24F},{sawAngle,0,0,3},{.32F,.34F,.33F,0});
    for (int vent=0;vent<4;++vent)
    {
      box(queue,sawPoint(.44F+static_cast<float>(vent)*.09F,side*1.08F,1.03F),{.035F,.035F,.20F},{sawAngle,0,0,3},{.17F,.18F,.16F,0});
    }
  }
  oval(queue,sawPoint(.40F,0,1.19F),{.32F,.34F,.15F},{sawAngle,0,0,3},dark);
  box(queue,sawPoint(.91F+sawLength*.5F,0,.98F),{sawLength,.31F,.15F},
    {sawAngle,0,0,3},steel);
  oval(queue,sawPoint(.91F+sawLength,0,.98F),{.31F,.31F,.15F},{sawAngle,0,0,3},steel);
  for (const float side : {-.18F,.18F})
  {
    box(queue,sawPoint(.91F+sawLength*.5F,side,.98F),{sawLength,.065F,.17F},{sawAngle,0,0,3},{.32F,.34F,.34F,0});
  }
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

auto Game::addWall(glm::vec2 start,glm::vec2 end) -> void
{
  const auto delta=end-start;
  const auto count=static_cast<int>(std::ceil(glm::length(delta)/wallCell));
  const auto step=delta/static_cast<float>(count);
  const bool alongX=std::abs(delta.x)>std::abs(delta.y);
  const glm::vec3 scale{alongX?std::abs(step.x):wallThickness,
    alongX?wallThickness:std::abs(step.y),wallHeight};
  m_walls.push_back({.first=m_blocks.size(),.count=static_cast<std::size_t>(count)});
  for (int i=0;i<count;++i)
  {
    m_blocks.push_back({.position={start+step*(static_cast<float>(i)+.5F),wallHeight*.5F},.scale=scale});
  }
}

auto Game::drawWalls(engine::RenderQueue& queue) const -> void
{
  for (const auto& wall : m_walls)
  {
    const auto end=wall.first+wall.count;
    auto first=wall.first;
    while (first<end)
    {
      if (!m_blocks[first].alive)
      {
        ++first;
        continue;
      }
      auto last=first;
      while (last+1U<end && m_blocks[last+1U].alive)
      {
        ++last;
      }
      const auto& a=m_blocks[first];
      const auto& b=m_blocks[last];
      const auto delta=b.position-a.position;
      const auto scale=a.scale+glm::vec3{std::abs(delta.x),std::abs(delta.y),0};
      box(queue,(a.position+b.position)*.5F,scale,{0,0,0,29},{1,1,1,0});
      first=last+1U;
    }
  }
}

auto Game::reset() -> void
{
  m_blocks.clear();
  m_walls.clear();
  m_bloodMarks.clear();
  m_bloodMarks.reserve(bloodMarkLimit);
  m_particles.clear();
  m_particles.reserve(particleLimit);
  m_position={-2,0};
  m_previous=m_position;
  m_facing=0;
  m_targetFacing=0;
  m_previousFacing=0;
  m_sawAngle=0.0F;
  m_previousSawAngle=m_sawAngle;
  m_sawHeight=.63F;
  m_previousSawHeight=m_sawHeight;
  m_deploy=0;
  m_previousDeploy=0;
  m_attacks=0;
  m_time=0;
  m_walk=0;
  m_previousWalk=0;
  m_sawLength=2.2F;
  m_destroyed=0;
  m_seed=725719U;
  m_cutting=false;
  m_enemies.clear();
  // Contiguous wall spans over a hidden local collision grid.
  addWall({1,-6},{1,6});
  addWall({13,-6},{13,6});
  addWall({1,-6},{6,-6});
  addWall({8,-6},{13,-6});
  addWall({1,6},{13,6});
  addWall({1,0},{5,0});
  addWall({7,0},{13,0});
  addWall({7,0},{7,2});
  addWall({7,4},{7,6});
  m_enemies.push_back({.position={-.8F,.12F},.previous={-.8F,.12F}});
  for (const auto& pos : {glm::vec2{3,-3},glm::vec2{10,-3},glm::vec2{4,3},
    glm::vec2{10,3},glm::vec2{11,4}})
  {
    m_enemies.push_back({.position=pos,.previous=pos,.patrol={.9F,0},.phase=random()*2.0F*pi});
  }
  for (int i=0;i<49;++i)
  {
    const auto col=static_cast<float>(i%7);
    const int rowIndex=i/7;
    const auto row=static_cast<float>(rowIndex);
    const glm::vec2 pos{-15.5F+col*4.4F,i<21?8.0F+row*1.65F:-8.0F-(row-3.0F)*2.1F};
    m_enemies.push_back({.position=pos,.previous=pos,
      .patrol=i%2==0?glm::vec2{1.4F,0}:glm::vec2{0,1.4F},.phase=static_cast<float>(i)*.83F});
  }
  m_remaining=static_cast<int>(m_enemies.size());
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
    const auto size=sparks?.025F+random()*.065F:(blood?.12F+random()*.22F:.07F+random()*.17F);
    m_particles.push_back({.position=position,.previous=position,.velocity={d*speed,1.0F+random()*5.0F},
      .lifetime=.45F+random()*(sparks?.7F:1.6F),.size=size,.spin=random()*7.0F,.spark=sparks,.blood=blood});
  }
}

auto Game::blocked(glm::vec2 position) const -> bool
{
  if (std::abs(position.x)>23.0F||std::abs(position.y)>23.0F)
  {
    return true;
  }
  return std::ranges::any_of(m_blocks,[position](const Block& block) -> bool
  {
    return block.alive&&
      std::abs(position.x-block.position.x)<block.scale.x*.5F+.28F&&
      std::abs(position.y-block.position.y)<block.scale.y*.5F+.28F;
  });
}

auto Game::cut(float angle) -> void
{
  const auto d=direction(angle);
  const auto end=m_position+d*(.9F+m_sawLength);
  const auto start=m_position+d*.30F;
  const auto segment=end-start;
  const auto distance=[&](glm::vec2 point) -> float
  {
    const auto t=std::clamp(glm::dot(point-start,segment)/glm::dot(segment,segment),0.0F,1.0F);
    return glm::length(point-start-segment*t);
  };
  for (auto& enemy : m_enemies)
  {
    if (enemy.alive && distance(enemy.position)<.60F)
    {
      enemy.alive=false;
      enemy.bleedTime=1.1F;
      enemy.bleedClock=0;
      --m_remaining;
      burst({enemy.position,.9F},110,false,true);
    }
  }
  for (auto& block : m_blocks)
  {
    if (block.alive && distance(glm::vec2{block.position.x,block.position.y})<.38F)
    {
      block.alive=false;
      ++m_destroyed;
      burst({block.position.x,block.position.y,.98F},18,false);
      burst({block.position.x,block.position.y,.98F},24,true);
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
      m_pressOrder.clear();
    }
    else if (event.pressed)
    {
      if (event.key==Key::Space && !m_pressed.contains(Key::Space))
      {
        ++m_attacks;
      }
      const bool newPress=m_pressed.insert(event.key).second;
      if (newPress)
      {
        m_pressOrder.push_back(event.key);
      }
      if (event.key==Key::R)
      {
        reset();
      }
      if (event.key==Key::N && newPress)
      {
        m_normalMapping=!m_normalMapping;
      }
      if ( event.key == Key::V && newPress )
      {
        m_surfaceDetails = !m_surfaceDetails;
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
      std::erase(m_pressOrder,event.key);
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
  // Resolve held keys independently per screen axis in physical press order.
  glm::vec2 movement{};
  for (const auto key : m_pressOrder)
  {
    if (key==Key::Right||key==Key::D)
    {
      movement.x=1.0F;
    }
    else if (key==Key::Left||key==Key::A)
    {
      movement.x=-1.0F;
    }
    else if (key==Key::Up||key==Key::W)
    {
      movement.y=1.0F;
    }
    else if (key==Key::Down||key==Key::S)
    {
      movement.y=-1.0F;
    }
  }
  if (glm::dot(movement,movement)>.01F)
  {
    // Fixed ISO camera: screen right is (+X,+Y), screen up is (-X,+Y).
    constexpr float axisScale = std::numbers::sqrt2_v<float> * .5F;
    movement = glm::normalize( glm::vec2{ ( movement.x - movement.y ) * axisScale,
                                         ( movement.x + movement.y ) * axisScale } );
    m_targetFacing = std::atan2( movement.y, movement.x );
    m_facing=turn(m_facing,m_targetFacing,dt*23.0F);
    const auto step=movement*dt*8.0F;
    if (!blocked(m_position+glm::vec2{step.x,0}))
    {
      m_position.x+=step.x;
    }
    if (!blocked(m_position+glm::vec2{0,step.y}))
    {
      m_position.y+=step.y;
    }
    m_walk+=dt*19.0F;
  }
  else
  {
    m_walk=turn(m_walk,0.0F,dt*10.0F);
  }
  m_sawLength=std::clamp(m_sawLength+dt*2.0F*(static_cast<float>(m_pressed.contains(Key::E))-
    static_cast<float>(m_pressed.contains(Key::Q))),.6F,3.8F);
  const bool heldSaw=m_pressed.contains(Key::Space);
  m_deploy=std::clamp(m_deploy+dt*(heldSaw?9.0F:-7.0F),0.0F,1.0F);
  m_cutting=heldSaw&&m_deploy>.85F;
  m_sawAngle=turn(m_sawAngle,m_facing,dt*16.0F);
  m_sawHeight=std::lerp(.63F,.98F,m_deploy);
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
      if (enemy.bleedTime>0.0F)
      {
        enemy.bleedTime-=dt;
        enemy.bleedClock-=dt;
        if (enemy.bleedClock<=0.0F)
        {
          enemy.bleedClock+=.09F;
          burst({enemy.position,.65F},26,false,true);
        }
      }
      continue;
    }
    const auto step=enemy.patrol*(std::cos(m_time*.8F+enemy.phase)*dt);
    if (glm::dot(step,step)>.000001F)
    {
      enemy.facing=std::atan2(step.y,step.x);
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
      if (p.blood)
      {
        if (m_bloodMarks.size()<bloodMarkLimit)
        {
          m_bloodMarks.push_back({.position={p.position.x,p.position.y},.size=p.size*3.1F,
            .angle=p.spin,.layer=9.0F+std::floor(std::fmod(p.spin,3.0F))});
        }
        p.lifetime=0.0F;
        continue;
      }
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
    recordIsoState(m_position.x,m_position.y,m_destroyed,static_cast<int>(m_particles.size()),m_sawLength,m_attacks,m_remaining,static_cast<int>(m_cutting));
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
  queue.setNormalMapping(m_normalMapping);
  box(queue,{0,0,-.13F},{50,50,.24F},{0,0,0,5},{1,1,1,0});
  box(queue,{7,0,-.015F},{12,12,.03F},{0,0,0,2},{1,1,1,0});
  const bool inside=p.x>1.0F&&p.x<13.0F&&std::abs(p.y)<6.0F;
  if (!inside)
  {
    for (const float side : {-1.0F,1.0F})
    {
      box(queue,{7,side*3.1F,3.95F},{12.7F,6.65F,.20F},{0,0,-side*.37F,side>0?7.0F:16.0F},{1,1,1,0});
      box(queue,{7,side*6.19F,2.77F},{12.8F,.19F,.23F},{0,0,0,14},{.61F,.46F,.35F,0});
    }
    box(queue,{7,0,5.16F},{12.9F,.34F,.23F},{0,0,0,14},{.84F,.74F,.62F,0});
    box(queue,{10,2,4.81F},{.88F,.90F,2.5F},{0,0,0,1},{.90F,.82F,.74F,0});
    box(queue,{10,2,6.10F},{1.10F,1.12F,.15F},{0,0,0,1},{.73F,.69F,.62F,0});
    for (const float x : {1.0F,13.0F})
    {
      for (int course=0;course<16;++course)
      {
        const float fraction=(static_cast<float>(course)+.5F)/16.0F;
        box(queue,{x,0,wallHeight+fraction*2.35F},{wallThickness,12.0F*(1.0F-fraction),2.35F/16.0F},{0,0,0,1},{1,1,1,0});
      }
    }
  }
  drawWalls(queue);
  // Individually textured 3D furniture; preserve the existing collision layout.
  for ( const auto& pos : {glm::vec2{3,-3},glm::vec2{10,3}} )
  {
    box(queue,{pos,.25F},{2.4F,1.25F,.36F},{0,0,0,14},{.82F,.71F,.60F,0});
    box(queue,{pos,.55F},{2.25F,1.17F,.30F},{0,0,0,21},{1,1,1,0});
    box(queue,{pos+glm::vec2{-.92F,0},.80F},{.16F,1.33F,1.28F},{0,0,0,14},{.72F,.55F,.39F,0});
  }
  for ( const auto& pos : {glm::vec2{4,4},glm::vec2{10,-4}} )
  {
    box(queue,{pos,.24F},{2.2F,.96F,.40F},{0,0,0,23},{1,1,1,0});
    box(queue,{pos,.53F},{2.1F,.89F,.27F},{0,0,0,19},{1,1,1,0});
    box(queue,{pos+glm::vec2{0,.39F},.90F},{2.2F,.24F,.80F},{0,0,0,18},{1,1,1,0});
    for ( const float side : {-.99F,.99F} )
    {
      box(queue,{pos+glm::vec2{side,0},.69F},{.24F,.99F,.50F},{0,0,0,20},{1,1,1,0});
    }
  }
  for ( const auto& pos : {glm::vec2{2,-5},glm::vec2{12,5}} )
  {
    box(queue,{pos,1.0F},{.95F,.72F,2.0F},{0,0,0,22},{1,1,1,0});
  }
  if ( m_surfaceDetails )
  {
    drawSurfaceDetails( queue );
    // Deliberately conspicuous temporary texture for the A5 visibility proof.
    shape( queue, engine::Mesh::Quad, {-4.5F, -2.0F, .024F},
           {2.8F, 2.8F, 1.0F}, {0.0F, 0.0F, 0.0F, 34.0F},
           {1.0F, 1.0F, 1.0F, 0.0F} );
  }
  for (const auto& mark : m_bloodMarks)
  {
    shape(queue,engine::Mesh::Quad,{mark.position,.031F},{mark.size,mark.size*.76F,1},
      {mark.angle,0,0,mark.layer},{1,1,1,0});
  }

  for (const auto& pos : {glm::vec2{-8.5F,3.0F},glm::vec2{-6.0F,7.0F},glm::vec2{-.5F,8.0F},
    glm::vec2{15.5F,5.0F},glm::vec2{8.5F,-8.5F},glm::vec2{-8.5F,-8.0F}})
  {
    box(queue,{pos,1.25F},{.42F,.42F,2.5F},{0,0,0,8},{.83F,.77F,.69F,0});
    for (int branch=0;branch<15;++branch)
    {
      const auto angle=static_cast<float>(branch)*2.39996F;
      const auto d=direction(angle);
      const auto z=2.15F+static_cast<float>(branch%5)*.49F;
      const auto radius=.55F+static_cast<float>(branch%3)*.17F;
      const auto shade=.70F+static_cast<float>(branch%4)*.08F;
      oval(queue,{pos+d*radius,z},{1.30F,1.12F,1.48F},{angle,0,.15F,15},{shade*.85F,shade,shade*.70F,0});
    }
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
  actor(queue,p,facing,phase,saw,m_sawLength,std::lerp(m_previousSawHeight,m_sawHeight,alpha),std::lerp(m_previousDeploy,m_deploy,alpha),m_cutting);
  for (const auto& enemy : m_enemies)
  {
    const auto ep=enemy.previous+(enemy.position-enemy.previous)*alpha;
    if (!enemy.alive)
    {
      shape(queue,engine::Mesh::Quad,{ep,.025F},{1.35F,1.1F,1.0F},{ep.x,0,0,10},{1,1,1,0});
      continue;
    }
    const auto d=direction(enemy.facing);
    const glm::vec2 side{-d.y,d.x};
    const auto sway=std::sin(m_time*8.0F+ep.x)*.18F;
    oval(queue,{ep,.88F},{.48F,.62F,.70F},{enemy.facing,0,0,4},{.30F,.26F,.19F,0});
    oval(queue,{ep+d*.07F,1.42F},{.38F,.42F,.44F},{enemy.facing,0,0,17},{.76F,.72F,.52F,0});
    for (const float sign : {-1.0F,1.0F})
    {
      oval(queue,{ep+side*(sign*.18F)+d*(sign*sway),.38F},{.23F,.24F,.68F},
        {enemy.facing,sign*sway,0,4},{.23F,.21F,.19F,0});
      oval(queue,{ep+side*(sign*.34F)+d*.17F,1.04F},{.60F,.18F,.20F},
        {enemy.facing,-.15F,0,17},{.68F,.63F,.46F,0});
    }
  }
  for (const auto& part : m_particles)
  {
    const auto pos=part.previous+(part.position-part.previous)*alpha;
    const float size=part.size;
    if (part.blood)
    {
      shape(queue,engine::Mesh::Quad,pos,{size*2.7F,size*2.7F,1.0F},{.785F,0,.81F,9.0F+std::floor(std::fmod(part.spin,3.0F))},{1,1,1,0});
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
  lights[0]={.positionRadius={p.x,p.y,2.0F,8.0F},.colorStrength={1.0F,.90F,.72F,2.6F}};
  lights[1]={.positionRadius={3.5F,-3.0F,2.4F,9.0F},.colorStrength={1.0F,.65F,.32F,2.3F}};
  lights[2]={.positionRadius={10.0F,3.0F,2.4F,9.0F},.colorStrength={.46F,.75F,1.0F,1.8F}};
  const auto tip=p+direction(saw)*(1.0F+m_sawLength);
  lights[3]={.positionRadius={tip.x,tip.y,1.4F,5.5F},.colorStrength={1.0F,.36F,.06F,m_cutting?8.5F:0.0F}};
}

auto Game::terminate() -> void
{
  m_pressed.clear();
  m_pressOrder.clear();
  m_engine=nullptr;
}
} // namespace game
