#include "game/Game.h"

#include <algorithm>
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

auto actor(engine::RenderQueue& queue,glm::vec2 position,float angle,float phase,float sawAngle,
  float sawLength,float sawHeight,float deploy,bool walking,float chainPhase) -> void
{
  const auto frame=walking?23.0F+std::floor(std::fmod(phase*1.25F,8.0F)):22.0F;
  shape(queue,engine::Mesh::Cutout,{position,.72F},{2.1F,2.1F,1},{angle,0,0,frame},{1,1,1,0});
  const auto d=direction(sawAngle);
  if (deploy<.05F)
  {
    const auto back=position-d*.25F;
    shape(queue,engine::Mesh::Cutout,{back,.95F},{1.25F,.49F,1},
      {sawAngle,-pi*.5F,0,67},{1,1,1,0});
    return;
  }
  sawLength=std::lerp(.60F,sawLength,deploy);
  const float length=.64F+sawLength;
  const auto center=position+d*(.28F+length*.5F);
  shape(queue,engine::Mesh::Cutout,{center,sawHeight},{length,.68F,1},{sawAngle,0,0,67},{1,1,1,0});
  // Fine moving chain teeth are real geometry at the blade edge.
  const glm::vec2 side{-d.y,d.x};
  constexpr float toothSpacing = .14F;
  const auto toothCount = static_cast<int>( std::ceil( ( sawLength - chainPhase ) / toothSpacing ) );
  for ( int tooth = 0; tooth < toothCount; ++tooth )
  {
    const float f = .91F + chainPhase + static_cast<float>( tooth ) * toothSpacing;
    for (const float sign : {-1.0F,1.0F})
    {
      box(queue,{position+d*f+side*(sign*.22F),sawHeight-.035F},{.09F,.075F,.07F},
        {sawAngle,0,0,3},{.75F,.79F,.83F,0});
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
      box(queue,(a.position+b.position)*.5F,scale,{0,0,0,1},{1,1,1,0});
      first=last+1U;
    }
  }
}

auto Game::reset() -> void
{
  m_blocks.clear();
  m_walls.clear();
  m_furniture.clear();
  m_chainPhase=0;
  m_walking=false;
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
  // Larger four-room house with real collision-backed furniture.
  addWall({1,-8},{1,8});
  addWall({19,-8},{19,8});
  addWall({1,-8},{8,-8});
  addWall({10,-8},{19,-8});
  addWall({1,8},{19,8});
  addWall({1,0},{6,0});
  addWall({8,0},{14,0});
  addWall({16,0},{19,0});
  addWall({10,-8},{10,-5});
  addWall({10,-3},{10,0});
  addWall({10,0},{10,3});
  addWall({10,5},{10,8});
  m_furniture={
    {.position={3.5F,-5.5F,.48F},.scale={2.8F,1.35F,.96F},.material=14},
    {.position={3.2F,-2.0F,.48F},.scale={2.8F,1.35F,.96F},.material=15},
    {.position={7.8F,-6.7F,.62F},.scale={2.9F,1.1F,1.24F},.material=16},
    {.position={14.5F,-5.5F,.35F},.scale={3.8F,1.5F,.70F},.material=17},
    {.position={17.2F,-6.7F,.58F},.scale={2.4F,.9F,1.16F},.material=16},
    {.position={3.8F,4.0F,.35F},.scale={3.8F,1.5F,.70F},.material=17},
    {.position={7.8F,6.7F,.58F},.scale={2.4F,.9F,1.16F},.material=16},
    {.position={14.5F,3.8F,.48F},.scale={3.0F,1.5F,.96F},.material=14},
    {.position={16.6F,6.5F,.48F},.scale={2.8F,1.35F,.96F},.material=15},
    {.position={12.0F,6.7F,.58F},.scale={2.4F,.9F,1.16F},.material=16}};
  m_enemies.push_back({.position={-.8F,.12F},.previous={-.8F,.12F}});
  for (const auto& pos : {glm::vec2{5,-3},glm::vec2{12,-3},glm::vec2{6,3},
    glm::vec2{12,2},glm::vec2{17,3}})
  {
    m_enemies.push_back({.position=pos,.previous=pos,.patrol={.9F,0},.phase=random()*2.0F*pi});
  }
  for (int i=0;i<49;++i)
  {
    const auto col=static_cast<float>(i%7);
    const int rowIndex=i/7;
    const auto row=static_cast<float>(rowIndex);
    const glm::vec2 pos{-15.5F+col*4.4F,i<21?10.0F+row*1.65F:-10.0F-(row-3.0F)*2.1F};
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
  if (std::ranges::any_of(m_furniture,[position](const Furniture& item) -> bool
  {
    return item.alive&&std::abs(position.x-item.position.x)<item.scale.x*.5F+.28F&&
      std::abs(position.y-item.position.y)<item.scale.y*.5F+.28F;
  }))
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
    if (enemy.alive && distance(enemy.position)<.68F)
    {
      enemy.alive=false;
      enemy.bleedTime=1.1F;
      enemy.bleedClock=0;
      --m_remaining;
      burst({enemy.position,.9F},110,false,true);
    }
  }
  for (auto& item : m_furniture)
  {
    if (item.alive && distance(glm::vec2{item.position.x,item.position.y})<
        std::min(item.scale.x,item.scale.y)*.5F+.25F)
    {
      item.alive=false;
      burst(item.position,75,false);
      burst(item.position,35,true);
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
      if (m_pressed.insert(event.key).second)
      {
        m_pressOrder.push_back(event.key);
      }
      if (event.key==Key::R)
      {
        reset();
      }
      if (event.key==Key::N)
      {
        m_normalMapping=!m_normalMapping;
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
  // Resolve held keys independently per axis in physical press order.
  glm::vec2 movement{};
  for (const auto key : m_pressOrder)
  {
    if (key==Key::Right||key==Key::D)
    {
      movement.x=1.0F;
      m_targetFacing=0.0F;
    }
    else if (key==Key::Left||key==Key::A)
    {
      movement.x=-1.0F;
      m_targetFacing=pi;
    }
    else if (key==Key::Up||key==Key::W)
    {
      movement.y=1.0F;
      m_targetFacing=pi*.5F;
    }
    else if (key==Key::Down||key==Key::S)
    {
      movement.y=-1.0F;
      m_targetFacing=-pi*.5F;
    }
  }
  m_walking=glm::dot(movement,movement)>.01F;
  if (m_walking)
  {
    movement=glm::normalize(movement);
    m_facing=turn(m_facing,m_targetFacing,dt*23.0F);
    const auto step=movement*dt*10.0F*.25F;
    for (int i=0;i<4;++i)
    {
      if (!blocked(m_position+step))
      {
        m_position+=step;
      }
      else
      {
        if (!blocked(m_position+glm::vec2{step.x,0})) m_position.x+=step.x;
        if (!blocked(m_position+glm::vec2{0,step.y})) m_position.y+=step.y;
      }
      if (m_cutting) cut(m_sawAngle);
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
    m_chainPhase=std::fmod(m_chainPhase+dt*9.0F,.14F);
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
          m_bloodMarks.push_back({.position={p.position.x,p.position.y},.size=p.size*1.65F,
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
  box(queue,{0,-9.6F,-.015F},{50,2.4F,.03F},{0,0,0,6},{1,1,1,0});
  box(queue,{10,0,-.015F},{18,16,.03F},{0,0,0,2},{1,1,1,0});
  const bool inside=p.x>1.0F&&p.x<19.0F&&std::abs(p.y)<8.0F;
  if (!inside)
  {
    for (const float side : {-1.0F,1.0F})
    {
      box(queue,{10,side*4.05F,4.43F},{18.6F,8.7F,.20F},{0,0,-side*.37F,side>0?7.0F:13.0F},{1,1,1,0});
    }
    for (const float x : {1.0F,19.0F})
    {
      for (int i=0;i<12;++i)
      {
        const float fraction=(static_cast<float>(i)+.5F)/12.0F;
        box(queue,{x,0,wallHeight+fraction*3.1F},{wallThickness,16.0F*(1.0F-fraction),3.1F/12.0F},{0,0,0,1},{1,1,1,0});
      }
    }
  }
  drawWalls(queue);
  for (const auto& item : m_furniture)
  {
    if (item.alive)
    {
      box(queue,item.position,item.scale,{0,0,0,item.material},{1,1,1,0});
    }
  }
  // Small grass accents use authored cutout artwork instead of spherical meshes.
  for (int y=-16;y<=16;++y)
  {
    for (int x=-16;x<=16;++x)
    {
      const auto fx=static_cast<float>(x)*1.45F;
      const auto fy=static_cast<float>(y)*1.45F;
      if ((fx>.5F&&fx<19.5F&&std::abs(fy)<8.5F)||std::abs(fy+9.6F)<1.5F) continue;
      if (std::abs(fx-p.x)>13.0F||std::abs(fy-p.y)>13.0F) continue;
      const int seed=(x+17)*193+(y+17)*79;
      const float jitter=static_cast<float>(seed%9)*.075F;
      shape(queue,engine::Mesh::Cutout,{fx+jitter,fy-jitter,.18F},{.55F,.55F,1},
        {.785F,0,.81F,18.0F+static_cast<float>(seed%4)},{.84F,.93F,.75F,0});
    }
  }
  for (const auto& mark : m_bloodMarks)
  {
    shape(queue,engine::Mesh::Quad,{mark.position,.031F},{mark.size,mark.size*.76F,1},
      {mark.angle,0,0,mark.layer},{.63F,.48F,.45F,0});
  }

  int treeIndex=0;
  for (const auto& pos : {glm::vec2{-8.5F,3.0F},glm::vec2{-6.0F,7.0F},glm::vec2{-.5F,10.0F},
    glm::vec2{21.0F,5.0F},glm::vec2{20.5F,-11.5F},glm::vec2{-8.5F,-8.0F},
    glm::vec2{-15,2},glm::vec2{-14,-13},glm::vec2{6,14},glm::vec2{15,15}})
  {
    shape(queue,engine::Mesh::Cutout,{pos,0},{4.5F,4.8F,1},
      {0,0,0,68.0F+static_cast<float>(treeIndex%4)},{1,1,1,0});
    ++treeIndex;
  }
  for (const auto& pos : {glm::vec2{-3.5F,5.2F},glm::vec2{-4.8F,-6.5F},glm::vec2{20.0F,-2.5F}})
  {
    box(queue,{pos,.32F},{1.0F,.72F,.64F},{.12F,0,0,2},{.94F,.90F,.85F,0});
    box(queue,{pos,.67F},{1.04F,.74F,.12F},{.12F,0,0,2},{.95F,.92F,.86F,0});
    for (const float x : {-.35F,.35F})
    {
      box(queue,{pos.x+x,pos.y,.37F},{.09F,.77F,.75F},{.12F,0,0,3},{.52F,.51F,.43F,0});
    }
    oval(queue,{pos.x,pos.y-.39F,.53F},{.16F,.09F,.17F},{0,0,0,3},{1,.67F,.15F,.18F});
  }
  actor(queue,p,facing,phase,saw,m_sawLength,std::lerp(m_previousSawHeight,m_sawHeight,alpha),std::lerp(m_previousDeploy,m_deploy,alpha),m_walking,m_chainPhase);
  int variant=0;
  for (const auto& enemy : m_enemies)
  {
    const auto ep=enemy.previous+(enemy.position-enemy.previous)*alpha;
    if (!enemy.alive)
    {
      shape(queue,engine::Mesh::Quad,{ep,.025F},{1.35F,1.1F,1.0F},{ep.x,0,0,10},{.65F,.46F,.44F,0});
    }
    else
    {
      const float frame=glm::dot(enemy.patrol,enemy.patrol)>.01F?
        1.0F+std::floor(std::fmod(m_time*16.0F+enemy.phase,8.0F)):0.0F;
      const float layer=31.0F+static_cast<float>(variant%4)*9.0F+frame;
      shape(queue,engine::Mesh::Cutout,{ep,.69F},{1.95F,1.95F,1},{enemy.facing,0,0,layer},{1,1,1,0});
    }
    ++variant;
  }
  for (const auto& part : m_particles)
  {
    const auto pos=part.previous+(part.position-part.previous)*alpha;
    const float size=part.size;
    if (part.blood)
    {
      oval(queue,pos,{size*.60F,size*.48F,size*.72F},{part.spin,0,0,3},{.44F,.035F,.025F,0});
    }
    else if (part.spark)
    {
      box(queue,pos,{size*2.7F,size,size},{part.spin,part.spin*.6F,0,4},{1,.52F,.12F,1.6F});
    }
    else
    {
      box(queue,pos,{size,size*.7F,size*.9F},{part.spin,part.spin*.8F,part.spin*.5F,1},{.90F,.81F,.67F,0});
    }
  }
  auto& lights=queue.lights();
  lights[0]={.positionRadius={p.x,p.y,2.6F,8.5F},.colorStrength={1.0F,.90F,.74F,2.6F}};
  lights[1]={.positionRadius={5.0F,-4.0F,2.4F,10.0F},.colorStrength={1.0F,.65F,.32F,2.3F}};
  lights[2]={.positionRadius={15.0F,4.0F,2.4F,10.0F},.colorStrength={.46F,.75F,1.0F,1.8F}};
  const auto tip=p+direction(saw)*(1.0F+m_sawLength);
  lights[3]={.positionRadius={tip.x,tip.y,1.7F,6.0F},.colorStrength={1.0F,.36F,.06F,m_cutting?8.5F:0.0F}};
}

auto Game::terminate() -> void
{
  m_pressed.clear();
  m_pressOrder.clear();
  m_engine=nullptr;
}
} // namespace game
