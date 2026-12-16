#include "game/Game.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>

#include "engine/CollisionHandler.h"
#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/RenderQueue.h"
#include "game/SceneEffects.h"

extern "C" auto recordCollisionState(unsigned int contact,unsigned int tests,int visible) -> void;
extern "C" auto recordEffectsState( int particles, int decals, int wallDecals,
                                    int emitters, int lights, int furniture,
                                    int lamps, int enemyLights ) -> void;
extern "C" auto recordIsoState(float x,float y,int destroyed,int particles,float length,int attacks,int remaining,int active) -> void;

namespace game
{
namespace
{
constexpr float pi=std::numbers::pi_v<float>;

constexpr float wallHeight=2.8F;
constexpr float wallThickness=.34F;
constexpr float wallCell=.25F;
constexpr engine::ObjectId playerId=1;
constexpr engine::ObjectId wallBase=100;
constexpr engine::ObjectId enemyBase=10000;
constexpr engine::ObjectId propBase=20000;
constexpr float lampHeight = 1.35F;
constexpr std::array<glm::vec4, 4> enemyLightColors{
    { { .30F, .85F, .44F, 2.4F },
      { .34F, .56F, 1.0F, 2.5F },
      { .92F, .30F, .62F, 2.4F },
      { 1.0F, .56F, .25F, 2.3F } } };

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

auto modelPart(engine::RenderQueue& queue,engine::Model model,glm::vec3 position,
               glm::vec3 scale,glm::vec4 rotation,glm::vec4 color) -> void
{
  queue.addModel(model,{.position=position,.scale=scale,.rotationMaterial=rotation,.color=color});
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
  modelPart(queue,engine::Model::ActorTorso,point(0,0,.91F+bob),{.56F,.67F,.77F},{angle,0,0,0},coat);
  modelPart(queue,engine::Model::ActorHead,point(.10F,0,1.49F+bob),{.45F,.46F,.48F},{angle,0,0,0},skin);
  for (const int i : {-1,1})
  {
    const auto side=static_cast<float>(i);
    const auto swing=std::sin(phase)*side*.24F;
    modelPart(queue,engine::Model::ActorLeg,point(swing*.45F,side*.17F,.43F),{.24F,.27F,.67F},{angle,swing,0,4},dark);
    modelPart(queue,engine::Model::ActorBoot,point(swing+.08F,side*.17F,.13F),{.40F,.28F,.25F},{angle,0,0,3},dark);
    modelPart(queue,engine::Model::ActorArm,point(.14F,side*.36F,1.12F+bob),{.28F,.29F,.47F},{angle,-.40F,0,4},coat);
  }
  if (deploy<.05F)
  {
    const auto back=point(-.38F,0,1.10F+bob);
    modelPart(queue,engine::Model::SawHousing,back,{.42F,.46F,.48F},{angle,0,0,13},{1.0F,.62F,.26F,0});
    const auto blade=std::min(sawLength,.93F);
    modelPart(queue,engine::Model::SawBlade,back+glm::vec3{0,0,.24F+blade*.5F},{blade,.29F,.12F},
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
    modelPart(queue,engine::Model::ActorForearm,(start+end)*.5F,{glm::length(delta)+.16F,.21F,.21F},
      {std::atan2(delta.y,delta.x),-std::atan2(delta.z,horizontal),0,4},coat);
    modelPart(queue,engine::Model::ActorHand,end,{.21F,.20F,.20F},{sawAngle,0,0,17},skin);
  }
  modelPart(queue,engine::Model::SawHousing,sawPoint(.61F,0,.98F),{.64F,.47F,.45F},{sawAngle,0,0,0},{1.0F,.70F,.30F,0});
  modelPart(queue,engine::Model::SawBlade,sawPoint(.91F+sawLength*.5F,0,.98F),{sawLength,.31F,.15F},{sawAngle,0,0,0},steel);
  modelPart(queue,engine::Model::SawTip,sawPoint(.91F+sawLength,0,.98F),{.31F,.31F,.15F},{sawAngle,0,0,0},steel);
  const auto teeth=static_cast<int>(sawLength/.14F);
  for (int i=0;i<teeth;++i)
  {
    const float f=.94F+static_cast<float>(i)*.14F+std::fmod(cutting?phase*.1F:0.0F,.12F);
    for (const float side : {-.17F,.17F})
    {
      modelPart(queue,engine::Model::SawTooth,sawPoint(f,side,.98F),{.12F,.10F,.19F},{sawAngle,0,0,3},{.85F,.87F,.89F,0});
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

auto Game::addWall(glm::vec2 start,glm::vec2 end,float bottom,float height) -> void
{
  const auto delta=end-start;
  const auto count=static_cast<int>(std::ceil(glm::length(delta)/wallCell));
  const auto step=delta/static_cast<float>(count);
  const bool alongX=std::abs(delta.x)>std::abs(delta.y);
  const glm::vec3 scale{alongX?std::abs(step.x):wallThickness,
    alongX?wallThickness:std::abs(step.y),height};
  Destructible wall{.id=wallBase+static_cast<engine::ObjectId>(m_destructibles.size()),
    .position={(start+end)*.5F,bottom+height*.5F},.scale=scale+glm::vec3{std::abs(delta.x-step.x),std::abs(delta.y-step.y),0},
    .fragments={}};
  wall.fragments.reserve(static_cast<std::size_t>(count));
  for (int i=0;i<count;++i)
  {
    const glm::vec3 center{start+step*(static_cast<float>(i)+.5F),bottom+height*.5F};
    wall.fragments.push_back({.collider={.offset=center-wall.position,.halfExtent=scale*.5F}});
  }
  m_destructibles.push_back(std::move(wall));
}

auto Game::addWindow() -> void
{
  // Real wall opening and a separately destructible, transparent pane.
  addWall({1,-6},{1,2.5F});
  addWall({1,4},{1,6});
  addWall({1,2.5F},{1,4},0.0F,1.0F);
  addWall({1,2.5F},{1,4},2.1F,.7F);
  Destructible pane{.id=wallBase+static_cast<engine::ObjectId>(m_destructibles.size()),
    .position={1,3.25F,1.55F},.scale={.045F,1.5F,1.1F},.fragments={},.glass=true};
  pane.fragments.push_back({.collider={.halfExtent=pane.scale*.5F},.material=3.0F});
  m_destructibles.push_back(std::move(pane));
}

auto Game::addLamp( engine::ObjectId id, glm::vec2 position ) -> void
{
  const glm::vec3 size{ .44F, .44F, lampHeight };
  Destructible lamp{ .id = id,
                     .position = { position, lampHeight * .5F },
                     .scale = size,
                     .fragments = {},
                     .lamp = true };
  lamp.fragments.push_back(
      { .collider = { .halfExtent = size * .5F }, .material = 4.0F } );
  m_destructibles.push_back( std::move( lamp ) );
  m_lights.set( id, { position, 1.30F }, 7.0F, { 1.0F, .66F, .30F, 4.0F } );
}

auto Game::addFurniture(engine::ObjectId id,glm::vec2 pos,engine::Model model,float yaw) -> void
{
  Destructible object{.id=id,.position={pos,0},.intact=model,.yaw=yaw,.fragments={}};
  object.fragments.reserve(12);
  const auto add=[&](engine::Model fragment,glm::vec3 center,glm::vec3 half,float material) -> void
  {
    const auto c=std::cos(yaw);
    const auto s=std::sin(yaw);
    object.fragments.push_back({.collider={.offset={center.x*c-center.y*s,center.x*s+center.y*c,center.z},
      .halfExtent=half,.rotation={yaw,0,0}},.model=fragment,.material=material});
  };
  if (model==engine::Model::Table)
  {
    object.scale={1.04F,.74F,.785F};
    add(engine::Model::TableFragmentTop,{0,0,.605F},{.52F,.37F,.18F},14);
    add(engine::Model::TableFragmentLeg0,{-.39F,.26F,.30F},{.05F,.05F,.30F},14);
    add(engine::Model::TableFragmentLeg1,{-.39F,-.26F,.30F},{.05F,.05F,.30F},14);
    add(engine::Model::TableFragmentLeg2,{.39F,.26F,.30F},{.05F,.05F,.30F},14);
    add(engine::Model::TableFragmentLeg3,{.39F,-.26F,.30F},{.05F,.05F,.30F},14);
  }
  else if (model==engine::Model::Bed)
  {
    object.scale={2.4F,1.33F,1.385F};
    object.color={.87F,.83F,.75F,0};
    add(engine::Model::BedFragment0_0,{0.0F,0.0F,0.24F},{1.2F,0.625F,0.16F},14);
    add(engine::Model::BedFragment0_1,{-1.03F,0.5F,0.1F},{0.065F,0.065F,0.1F},14);
    add(engine::Model::BedFragment0_2,{-1.03F,-0.5F,0.1F},{0.065F,0.065F,0.1F},14);
    add(engine::Model::BedFragment0_3,{1.03F,0.5F,0.1F},{0.065F,0.065F,0.1F},14);
    add(engine::Model::BedFragment0_4,{1.03F,-0.5F,0.1F},{0.065F,0.065F,0.1F},14);
    add(engine::Model::BedFragment0_5,{-1.1F,0.0F,0.76F},{0.085F,0.665F,0.625F},14);
    add(engine::Model::BedFragment0_6,{1.12F,0.0F,0.4F},{0.065F,0.63F,0.34F},14);
    add(engine::Model::BedFragment1_0,{0.0F,0.0F,0.53F},{1.09F,0.58F,0.16F},21);
    add(engine::Model::BedFragment2_0,{-0.67F,0.28F,0.76F},{0.24F,0.25F,0.07F},4);
    add(engine::Model::BedFragment2_1,{-0.67F,-0.28F,0.76F},{0.24F,0.25F,0.07F},4);
  }
  else if (model==engine::Model::Cabinet)
  {
    object.scale={0.99F,0.884F,2.015F};
    object.color={.85F,.78F,.66F,0};
    add(engine::Model::CabinetFragment0_0,{0.0F,0.0F,1.0F},{0.475F,0.36F,0.965F},14);
    add(engine::Model::CabinetFragment0_1,{0.0F,0.0F,1.97F},{0.495F,0.375F,0.045F},14);
    add(engine::Model::CabinetFragment0_2,{0.0F,0.0F,0.08F},{0.49F,0.375F,0.065F},14);
    add(engine::Model::CabinetFragment0_3,{0.0F,-0.38F,0.24F},{0.43F,0.025F,0.12F},14);
    add(engine::Model::CabinetFragment1_0,{-0.23F,-0.37F,1.12F},{0.215F,0.028F,0.785F},22);
    add(engine::Model::CabinetFragment1_1,{0.23F,-0.37F,1.12F},{0.215F,0.028F,0.785F},22);
    add(engine::Model::CabinetFragment2_0,{-0.041F,-0.42F,1.03F},{0.017F,0.022F,0.09F},3);
    add(engine::Model::CabinetFragment2_1,{0.041F,-0.42F,1.03F},{0.017F,0.022F,0.09F},3);
  }
  else if (model==engine::Model::Stool)
  {
    object.scale={0.8F,0.7F,0.7F};
    object.color={.73F,.59F,.43F,0};
    add(engine::Model::StoolFragment0_0,{0.0F,0.0F,0.64F},{0.4F,0.35F,0.06F},14);
    add(engine::Model::StoolFragment0_1,{-0.29F,0.24F,0.28F},{0.05F,0.05F,0.28F},14);
    add(engine::Model::StoolFragment0_2,{-0.29F,-0.24F,0.28F},{0.05F,0.05F,0.28F},14);
    add(engine::Model::StoolFragment0_3,{0.29F,0.24F,0.28F},{0.05F,0.05F,0.28F},14);
    add(engine::Model::StoolFragment0_4,{0.29F,-0.24F,0.28F},{0.05F,0.05F,0.28F},14);
    add(engine::Model::StoolFragment0_5,{0.0F,0.24F,0.21F},{0.29F,0.033F,0.033F},14);
    add(engine::Model::StoolFragment0_6,{0.0F,-0.24F,0.21F},{0.29F,0.033F,0.033F},14);
  }
  else
  {
    object.scale={2.22F,1.0F,1.24F};
    add(engine::Model::CouchFragment0_0,{-.90F,.32F,.09F},{.07F,.07F,.09F},14);
    add(engine::Model::CouchFragment0_1,{-.90F,-.32F,.09F},{.07F,.07F,.09F},14);
    add(engine::Model::CouchFragment0_2,{.90F,.32F,.09F},{.07F,.07F,.09F},14);
    add(engine::Model::CouchFragment0_3,{.90F,-.32F,.09F},{.07F,.07F,.09F},14);
    add(engine::Model::CouchFragment1_0,{0,0,.28F},{1.1F,.48F,.20F},23);
    add(engine::Model::CouchFragment2_0,{-.53F,-.04F,.54F},{.49F,.38F,.125F},19);
    add(engine::Model::CouchFragment2_1,{.53F,-.04F,.54F},{.49F,.38F,.125F},19);
    add(engine::Model::CouchFragment3_0,{-.53F,.36F,.88F},{.51F,.14F,.36F},18);
    add(engine::Model::CouchFragment3_1,{.53F,.36F,.88F},{.51F,.14F,.36F},18);
    add(engine::Model::CouchFragment4_0,{-.99F,0,.67F},{.12F,.48F,.27F},20);
    add(engine::Model::CouchFragment4_1,{.99F,0,.67F},{.12F,.48F,.27F},20);
  }
  m_destructibles.push_back(std::move(object));
}

auto Game::rebuildCollider(const Destructible& object) -> void
{
  engine::CompoundCollider compound{.id=object.id,.position=object.position,.shapes={}};
  if (!object.damaged && object.intact!=engine::Model::Table)
  {
    const float z=object.intact==engine::Model::Count?0.0F:object.scale.z*.5F;
    compound.shapes.push_back({.offset={0,0,z},.halfExtent=object.scale*.5F,.rotation={object.yaw,0,0}});
  }
  else
  {
    compound.shapes.reserve(object.fragments.size());
    for (const auto& fragment : object.fragments)
      if (fragment.alive) compound.shapes.push_back(fragment.collider);
  }
  m_registry.insert(std::move(compound));
  engine::CompoundCollider damage{.id=object.id,.position=object.position,.shapes={}};
  damage.shapes.reserve(object.fragments.size());
  for (const auto& fragment : object.fragments)
  {
    if (!fragment.alive) continue;
    auto collider=fragment.collider;
    collider.type=engine::CollisionType::NonBlocking;
    damage.shapes.push_back(collider);
  }
  m_damageRegistry.insert(std::move(damage));
  if (object.damaged) m_effects.removeUnsupported(m_damageRegistry,object.id);
}

auto Game::drawDestructibles(engine::RenderQueue& queue) const -> void
{
  for (const auto& object : m_destructibles)
  {
    if ( object.lamp )
    {
      if ( !object.damaged )
      {
        const glm::vec3 base{ object.position.x, object.position.y, 0 };
        box( queue, base + glm::vec3{ 0, 0, .07F }, { .39F, .38F, .14F },
             { 0, 0, 0, 4 }, { .33F, .24F, .13F, 0 } );
        box( queue, base + glm::vec3{ 0, 0, .61F }, { .08F, .08F, 1.10F },
             { 0, 0, 0, 4 }, { .45F, .32F, .16F, 0 } );
        shape( queue, engine::Mesh::Sphere, base + glm::vec3{ 0, 0, 1.19F },
               { .46F, .44F, .32F }, { 0, 0, 0, 4 },
               { 1.0F, .68F, .32F, .85F } );
      }
      continue;
    }
    if (object.glass)
    {
      if (!object.damaged)
        queue.addTransparent({.position=object.position,.scale={object.scale.z,object.scale.y,1},
          .rotationMaterial={0,pi*.5F,0,36},.color={.32F,.58F,.64F,.30F}});
      continue;
    }
    if (!object.damaged)
    {
      if (object.intact==engine::Model::Count)
        box(queue,object.position,object.scale,{0,0,0,29},{1,1,1,0});
      else
        queue.addModel(object.intact,{.position=object.position,.scale={1,1,1},
          .rotationMaterial={object.yaw,0,0,0},.color=object.color});
      continue;
    }
    for (const auto& fragment : object.fragments)
    {
      if (!fragment.alive) continue;
      if (fragment.model==engine::Model::Count)
        box(queue,object.position+fragment.collider.offset,fragment.collider.halfExtent*2.0F,
          {0,0,0,fragment.material},{1,1,1,0});
      else
        queue.addModel(fragment.model,{.position=object.position,.scale={1,1,1},
          .rotationMaterial={object.yaw,0,0,0},.color=object.color});
    }
  }
}

auto Game::reset() -> void
{
  m_destructibles.clear();
  m_effects.clear();
  m_lights.clear();
  m_bleeding.clear();
  m_bleeding.reserve(55);
  m_sawEmitter=ParticleEmitter{ParticleType::Spark,55.0F};
  m_chimneyEmitter=ParticleEmitter{ParticleType::Smoke,14.0F};
  m_selectedLights=0;
  m_furnitureDestroyed=0;
  m_lights.set(5,{-8.5F,3.0F,2.1F},6.0F,{.55F,.72F,.38F,1.6F});
  m_lights.set(6,{13.5F,-7.0F,2.6F},8.0F,{.85F,.50F,.25F,1.5F});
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
  addWindow();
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
  registerColliders();
}

auto Game::initialize(engine::Engine& engine) -> void
{
  m_engine=&engine;
  reset();
}

auto Game::registerColliders() -> void
{
  m_registry.clear();
  m_damageRegistry.clear();
  m_contact=0;
  m_shapeTests=0;
  const auto add=[this](engine::ObjectId id,glm::vec3 pos,glm::vec3 half,glm::vec3 offset={},float yaw=0.0F) -> void
  {
    m_registry.insert({.id=id,.position=pos,.shapes={{.offset=offset,.halfExtent=half,.rotation={yaw,0,0}}}});
  };
  add(playerId,{m_position,0},{.24F,.24F,.76F},{0,0,.8F});
  engine::ObjectId id=propBase;
  for (const auto& pos : {glm::vec2{3,-3},glm::vec2{10,3}})
    addFurniture(id++,pos,engine::Model::Bed,0.0F);
  for (const auto& pos : {glm::vec2{4,4},glm::vec2{10,-4}})
    addFurniture(id++,pos,engine::Model::Couch,0.0F);
  for (const auto& pos : {glm::vec2{2,-5},glm::vec2{12,5}})
    addFurniture(id++,pos,engine::Model::Cabinet,0.0F);
  for (const auto& pos : {glm::vec2{-8.5F,3.0F},glm::vec2{-6.0F,7.0F},glm::vec2{-.5F,8.0F},
    glm::vec2{15.5F,5.0F},glm::vec2{8.5F,-8.5F},glm::vec2{-8.5F,-8.0F}})
    add(id++,{pos,0},{.26F,.26F,1.3F},{0,0,1.3F});
  for (const auto& pos : {glm::vec2{3.5F,5.2F},glm::vec2{-4.8F,-6.5F},glm::vec2{5.0F,-2.5F}})
  {
    addFurniture(id++,pos,engine::Model::Table,.12F);
  }
  addFurniture(id++,{5.8F,-2.2F},engine::Model::Stool,.2F);
  addLamp( id++, { 1.55F, -.42F } );
  addLamp( id++, { 1.85F, 3.25F } );
  addLamp( id++, { 10.0F, 1.70F } );
  for (const auto& object : m_destructibles) rebuildCollider(object);
  // Preserve the original playable boundaries, as real three-dimensional boxes.
  for (const float sign : {-1.0F,1.0F})
  {
    add(id++,{sign*23.5F,0,2},{.5F,24,2});
    add(id++,{0,sign*23.5F,2},{24,.5F,2});
  }
  for (std::size_t i=0;i<m_enemies.size();++i)
  {
    auto& enemy=m_enemies.at(i);
    enemy.id=enemyBase+static_cast<engine::ObjectId>(i);
    // Initial spawn must not intersect furniture or another actor.
    auto candidate=engine::CompoundCollider{.id=enemy.id,.position={enemy.position,0},
      .shapes={{.offset={0,0,.76F},.halfExtent={.22F,.22F,.72F}}}};
    for (int attempt=0;attempt<24;++attempt)
    {
      if (engine::CollisionHandler::checkOverlap(m_registry,candidate).empty()) break;
      candidate.position.y+=.32F;
    }
    enemy.position={candidate.position.x,candidate.position.y};
    enemy.previous=enemy.position;
    m_registry.insert(std::move(candidate));
  }
}

auto Game::moveActor(engine::ObjectId id,glm::vec2 step) -> glm::vec2
{
  auto position=m_registry.objects().at(id).position;
  glm::vec3 remaining{step,0};
  for (int iteration=0;iteration<3;++iteration)
  {
    if (glm::dot(remaining,remaining)<1.e-10F) break;
    const auto target=position+remaining;
    const auto result=engine::CollisionHandler::checkMovement(m_registry,id,target);
    m_shapeTests+=result.shapeTests;
    position=result.allowedPosition;
    m_registry.move(id,position);
    if (id==playerId&&!result.contacts.empty()) m_contact=result.contacts.front().objectId;
    remaining=target-position;
    bool blocked=false;
    for (const auto& hit : result.contacts)
    {
      if (hit.type!=engine::CollisionType::Blocking) continue;
      const auto inward=glm::dot(remaining,hit.normal);
      if (inward<0.0F) remaining-=hit.normal*inward;
      blocked=true;
    }
    if (!blocked) break;
  }
  return {position.x,position.y};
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
      m_registry.erase(enemy.id);
      m_lights.erase( enemy.id );
      --m_remaining;
      m_effects.emit(ParticleType::Blood,{enemy.position,.9F},110);
      m_effects.emit( ParticleType::Bone, { enemy.position, .85F }, 24 );
      m_bleeding.emplace_back(ParticleType::Blood,90.0F,1.1F,glm::vec3{enemy.position,.65F});
    }
  }
  // Use one query for every prepared fragment, regardless of render asset origin.
  const engine::CompoundCollider blade{.id=playerId,.position={start,.80F},
    .shapes={{.halfExtent={.24F,.24F,.85F}}}};
  auto hits=engine::CollisionHandler::checkMovement(m_damageRegistry,blade,{end,.80F}).contacts;
  const auto initial=engine::CollisionHandler::checkOverlap(m_damageRegistry,blade);
  hits.insert(hits.end(),initial.begin(),initial.end());
  if (hits.empty()) return;
  for (auto& object : m_destructibles)
  {
    bool changed=false;
    const auto destroy=[&](DamageFragment& fragment) -> void
    {
      if (!fragment.alive) return;
      fragment.alive=false;
      changed=true;
      ++m_destroyed;
      if ( object.lamp ) m_lights.erase( object.id );
      const auto center=object.position+fragment.collider.offset;
      if (object.intact!=engine::Model::Count) ++m_furnitureDestroyed;
      m_effects.emit(ParticleType::Debris,center,18,fragment.material);
      m_effects.emit(ParticleType::Spark,center,24);
    };
    // Keep the index mapping stable until all contacts for this object are consumed.
    std::size_t activeIndex=0;
    for (auto& fragment : object.fragments)
    {
      if (!fragment.alive) continue;
      const auto index=activeIndex++;
      if (!std::ranges::any_of(hits,[&](const engine::CollisionHit& hit) -> bool
        { return hit.objectId==object.id&&hit.targetShape==index; })) continue;
      destroy(fragment);
    }
    if (changed)
    {
      // Simple support failure, not rigid-body physics. An inaccessible upper
      // part must not float forever once the cabinet carcass is gone.
      if (object.intact==engine::Model::Cabinet && !object.fragments.front().alive)
      {
        for (auto& fragment : object.fragments) destroy(fragment);
      }
      if (object.intact==engine::Model::Bed && !object.fragments.front().alive)
      {
        for (std::size_t i=7;i<object.fragments.size();++i) destroy(object.fragments.at(i));
      }
      object.damaged=true;
      rebuildCollider(object);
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
      if (event.key==Key::K && newPress) m_showColliders=!m_showColliders;
      if (event.key==Key::B)
      {
        m_effects.emit(ParticleType::Spark,{m_position,.9F},5000);
        m_effects.emit(ParticleType::Debris,{m_position,.6F},2000);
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
  m_contact=0;
  m_shapeTests=0;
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
    m_position=moveActor(playerId,step);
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
    if (!enemy.alive) continue;
    const auto step=enemy.patrol*(std::cos(m_time*.8F+enemy.phase)*dt);
    if (glm::dot(step,step)>.000001F)
    {
      enemy.facing=std::atan2(step.y,step.x);
      enemy.position=moveActor(enemy.id,step);
    }
  }
  m_sawEmitter.setOffset({1.0F+m_sawLength,0,m_sawHeight});
  m_sawEmitter.setPose({m_position,0},m_sawAngle);
  if (m_cutting) m_sawEmitter.advance(m_effects,dt);
  m_chimneyEmitter.setPose({10,2,6.20F},0.0F);
  m_chimneyEmitter.advance(m_effects,dt);
  for (auto& emitter : m_bleeding) emitter.advance(m_effects,dt);
  std::erase_if(m_bleeding,[](const ParticleEmitter& emitter) -> bool {return emitter.expired();});
  m_effects.update(m_damageRegistry,dt);
  if (++m_reportTicks>=5)
  {
    m_reportTicks=0;
    const auto lamps = std::ranges::count_if(
        m_destructibles,
        [ this ]( const Destructible& object ) -> bool
        {
          return object.lamp && m_lights.contains( object.id );
        } );
    const auto enemyLights =
        std::ranges::count_if( m_enemies,
                               [ this ]( const Enemy& enemy ) -> bool
                               {
                                 return m_lights.contains( enemy.id );
                               } );
    recordEffectsState( static_cast<int>( m_effects.particleCount() ),
                        static_cast<int>( m_effects.decalCount() ),
                        static_cast<int>( m_effects.surfaceDecalCount() ),
                        static_cast<int>( m_bleeding.size() + 2U ),
                        static_cast<int>( m_selectedLights ),
                        m_furnitureDestroyed, static_cast<int>( lamps ),
                        static_cast<int>( enemyLights ) );
    recordCollisionState(m_contact,static_cast<unsigned int>(m_shapeTests),m_showColliders?1:0);
    recordIsoState(m_position.x,m_position.y,m_destroyed,static_cast<int>(m_effects.particleCount()),m_sawLength,m_attacks,m_remaining,static_cast<int>(m_cutting));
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
  drawDestructibles(queue);
  // External model assets; preserve the existing collision layout.



  if ( m_surfaceDetails )
  {
    drawSurfaceDetails( queue );
  }


  for (const auto& pos : {glm::vec2{-8.5F,3.0F},glm::vec2{-6.0F,7.0F},glm::vec2{-.5F,8.0F},
    glm::vec2{15.5F,5.0F},glm::vec2{8.5F,-8.5F},glm::vec2{-8.5F,-8.0F}})
  {
    queue.addModel(engine::Model::Tree,{.position={pos,0.0F},.scale={1.0F,1.0F,1.0F},
      .rotationMaterial={pos.x*.4F,0,0,0},.color={.85F,.85F,.78F,0}});
  }


  for (const auto& pos : {glm::vec2{-9,4},glm::vec2{-7,7},glm::vec2{-1,8},
    glm::vec2{14.5F,5},glm::vec2{8,-9},glm::vec2{-9,-8},glm::vec2{2,7.2F},
    glm::vec2{12,-7.4F},glm::vec2{-4,-8},glm::vec2{15,-3}})
  {
    const auto size=.72F+.18F*std::sin(pos.x);
    queue.addModel(engine::Model::Shrub,{.position={pos,0.0F},.scale={size,size,size},
      .rotationMaterial={pos.y,0,0,0},.color={.65F,.78F,.49F,0}});
    for (int i=0;i<8;++i)
    {
      const auto angle=static_cast<float>(i)*2.39996F;
      const auto offset=direction(angle)*(.65F+.17F*static_cast<float>(i));
      const auto grassSize=.65F+.13F*static_cast<float>(i%4);
      queue.addModel(engine::Model::Grass,{.position={pos+offset,0.0F},
        .scale={grassSize,grassSize,grassSize},.rotationMaterial={angle,0,0,0},
        .color={.65F,.78F,.47F,0}});
    }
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
    const auto lightIndex = static_cast<std::size_t>( enemy.id - enemyBase );
    if ( lightIndex < enemyLightColors.size() )
    {
      const Attachment enemyLight{ { .22F, 0, 1.12F } };
      m_lights.set( enemy.id,
                    enemyLight.worldPosition( { ep, 0 }, enemy.facing ), 5.0F,
                    enemyLightColors.at( lightIndex ) );
    }
    const auto d=direction(enemy.facing);
    const glm::vec2 side{-d.y,d.x};
    const auto sway=std::sin(m_time*8.0F+ep.x)*.18F;
    modelPart(queue,engine::Model::ActorTorso,{ep,.88F},{.48F,.62F,.70F},{enemy.facing,0,0,4},{.30F,.26F,.19F,0});
    modelPart(queue,engine::Model::EnemyHead,{ep+d*.07F,1.42F},{.38F,.42F,.44F},{enemy.facing,0,0,17},{.76F,.72F,.52F,0});
    for (const float sign : {-1.0F,1.0F})
    {
      modelPart(queue,engine::Model::ActorLeg,{ep+side*(sign*.18F)+d*(sign*sway),.38F},{.23F,.24F,.68F},
        {enemy.facing,sign*sway,0,4},{.23F,.21F,.19F,0});
      modelPart(queue,engine::Model::ActorForearm,{ep+side*(sign*.34F)+d*.17F,1.04F},{.60F,.18F,.20F},
        {enemy.facing,-.15F,0,17},{.68F,.63F,.46F,0});
    }
  }
  m_effects.draw(queue,m_damageRegistry,alpha);
  if (m_showColliders)
  {
    for (const auto& [id,object] : m_registry.objects())
    {
      for (const auto& collider : object.shapes)
      {
        const auto center=object.position+collider.offset;
        const auto half=collider.halfExtent;
        const glm::vec4 color=id==m_contact?glm::vec4{1,.25F,.1F,.9F}:glm::vec4{.15F,1,.25F,.65F};
        // Actual collider edges, not a second opaque model. Current debug shapes use yaw only.
        const auto yaw=collider.rotation.x;
        const auto rotate=[yaw](glm::vec3 local) -> glm::vec3
        {
          return {local.x*std::cos(yaw)-local.y*std::sin(yaw),local.x*std::sin(yaw)+local.y*std::cos(yaw),local.z};
        };
        constexpr float thickness=.018F;
        for (const float sign : {-1.0F,1.0F})
        {
          for (const float side : {-1.0F,1.0F})
          {
            box(queue,center+rotate({0,side*half.y,sign*half.z}),{half.x*2,thickness,thickness},{yaw,0,0,4},color);
            box(queue,center+rotate({side*half.x,0,sign*half.z}),{thickness,half.y*2,thickness},{yaw,0,0,4},color);
            box(queue,center+rotate({side*half.x,sign*half.y,0}),{thickness,thickness,half.z*2},{yaw,0,0,4},color);
          }
        }
      }
    }
  }
  // Light positions use the same interpolated pose as their visible owners.
  const Attachment playerLight{{0,0,2.0F}};
  const Attachment sawLight{{1.0F+m_sawLength,0,1.4F}};
  m_lights.set(1,playerLight.worldPosition({p,0},facing),8.0F,{1.0F,.90F,.72F,2.6F});
  m_lights.set(2,sawLight.worldPosition({p,0},saw),5.5F,{1.0F,.36F,.06F,m_cutting?8.5F:0.0F});
  queue.setAmbient( { .30F, .32F, .36F } );
  m_selectedLights=m_lights.submit(queue,{p,.6F});
}

auto Game::terminate() -> void
{
  m_pressed.clear();
  m_pressOrder.clear();
  m_engine=nullptr;
}
} // namespace game
