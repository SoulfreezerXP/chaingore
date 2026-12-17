#include "game/SceneEffects.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <utility>

#include "engine/CollisionHandler.h"
#include "engine/IsoView.h"
#include "engine/RenderQueue.h"

namespace game
{
namespace
{
constexpr float pi=std::numbers::pi_v<float>;
constexpr std::size_t particleLimit=20000;
constexpr std::size_t decalLimit=9000;
constexpr float probeRadius=.012F;
constexpr float ground=.032F;

auto rotateYaw(glm::vec3 point,float yaw) -> glm::vec3
{
  const auto c=std::cos(yaw);
  const auto s=std::sin(yaw);
  return {point.x*c-point.y*s,point.x*s+point.y*c,point.z};
}

constexpr float decalCellSize = 4.0F;
auto floorCell( glm::vec3 position ) -> std::pair<int, int>
{
  return { static_cast<int>( std::floor( position.x / decalCellSize ) ),
           static_cast<int>( std::floor( position.y / decalCellSize ) ) };
}

auto supportYaw(const engine::CompoundCollider& support) -> float
{
  return support.shapes.front().rotation.x;
}
} // namespace

auto Attachment::worldPosition(glm::vec3 origin,float yaw) const -> glm::vec3
{
  return origin+rotateYaw(m_offset,yaw);
}

auto ParticleSystem::clear() -> void
{
  m_particles.clear();
  m_particles.reserve(particleLimit);
  m_floor.clear();
  m_attached.clear();
  m_decalCount = 0;
  m_surfaceCount = 0;
  m_seed=468027U;
}

auto ParticleSystem::random() -> float
{
  m_seed^=m_seed<<13U;
  m_seed^=m_seed>>17U;
  m_seed^=m_seed<<5U;
  return static_cast<float>(m_seed>>8U)/16777216.0F;
}

auto ParticleSystem::emit( ParticleType type, glm::vec3 position, int count,
                           float material, engine::ObjectId owner ) -> void
{
  for (int i=0;i<count && m_particles.size()<particleLimit;++i)
  {
    const auto angle=random()*2.0F*pi;
    const auto speed=1.0F+random()*(type==ParticleType::Spark?8.0F:4.0F);
    const glm::vec3 velocity{std::cos(angle)*speed,std::sin(angle)*speed,1.0F+random()*5.0F};
    Particle particle{.position=position,.previous=position,.velocity=velocity,.spin=random()*7.0F,
      .material=material,.type=type,.owner=owner};
    switch (type)
    {
      case ParticleType::Blood:
        particle.size = .055F + random() * .17F;
        particle.duration=1.5F+random()*.8F;
        break;
      case ParticleType::Spark:
        particle.size=.025F+random()*.065F;
        particle.duration=.3F+random()*.6F;
        break;
      case ParticleType::Bone:
      case ParticleType::Debris:
        particle.size=.07F+random()*.17F;
        particle.duration=.6F+random()*1.45F;
        break;
      case ParticleType::Smoke:
        particle.size=.35F+random()*.28F;
        particle.duration=3.0F+random()*1.2F;
        particle.velocity={velocity.x*.075F+.18F,velocity.y*.075F,.85F+random()*.45F};
        break;
    }
    particle.lifetime=particle.duration;
    m_particles.push_back(particle);
  }
}

auto ParticleSystem::addDecal(const engine::WorldRegistry& surfaces,glm::vec3 position,glm::vec3 normal,
  engine::ObjectId support,float size,float spin) -> void
{
  if ( m_decalCount >= decalLimit ) return;
  if (support!=0)
  {
    const auto found=surfaces.objects().find(support);
    if (found==surfaces.objects().end()) return;
    const auto yaw=supportYaw(found->second);
    position=rotateYaw(position-found->second.position,-yaw);
    normal=rotateYaw(normal,-yaw);
  }
  ++m_decalCount;
  if ( support != 0 ) ++m_surfaceCount;
  auto& group =
      support == 0 ? m_floor[ floorCell( position ) ] : m_attached[ support ];
  group.push_back( { .position = position,
                     .normal = normal,
                     .size = size,
                     .angle = spin,
                     .layer = 9.0F + std::floor( std::fmod( spin, 3.0F ) ) } );
}

auto ParticleSystem::update(const engine::WorldRegistry& surfaces,float dt) -> void
{
  // Visual particles are not registered world objects. Only blood requests surface collision.
  engine::CompoundCollider probe{.shapes={{.halfExtent={probeRadius,probeRadius,probeRadius}}}};
  for (auto& particle : m_particles)
  {
    particle.previous=particle.position;
    particle.lifetime-=dt;
    if (particle.lifetime<=0.0F) continue;
    if (particle.type==ParticleType::Smoke)
    {
      particle.velocity.x+=std::sin(particle.spin+particle.lifetime*2.0F)*dt*.12F;
      particle.velocity.y+=std::cos(particle.spin+particle.lifetime*2.0F)*dt*.12F;
      particle.position+=particle.velocity*dt;
      continue;
    }
    particle.velocity.z-=dt*10.0F;
    const auto target=particle.position+particle.velocity*dt;
    if (particle.type==ParticleType::Blood)
    {
      probe.position=particle.position;
      const auto collision=engine::CollisionHandler::checkMovement(surfaces,probe,target);
      float groundFraction=2.0F;
      if (target.z<=ground)
      {
        const auto dz=particle.position.z-target.z;
        groundFraction=dz>0.0F?std::clamp((particle.position.z-ground)/dz,0.0F,1.0F):0.0F;
      }
      if (!collision.contacts.empty() && collision.contacts.front().fraction<=groundFraction)
      {
        const auto& hit=collision.contacts.front();
        const auto contact=particle.position+(target-particle.position)*hit.fraction;
        // A swept cube reports its center; move back to the contacted face.
        const auto extent=probeRadius*(std::abs(hit.normal.x)+std::abs(hit.normal.y)+std::abs(hit.normal.z));
        const auto surface=contact-hit.normal*(extent-.006F);
        addDecal(surfaces,surface,hit.normal,hit.objectId,std::min(particle.size*2.1F,.30F),particle.spin);
        particle.lifetime=0.0F;
        continue;
      }
      if (groundFraction<=1.0F)
      {
        auto contact=particle.position+(target-particle.position)*groundFraction;
        contact.z=ground;
        addDecal(surfaces,contact,{0,0,1},0,particle.size*3.1F,particle.spin);
        particle.lifetime=0.0F;
        continue;
      }
    }
    particle.position=target;
    if (particle.position.z<particle.size*.5F)
    {
      particle.position.z=particle.size*.5F;
      particle.velocity.z=std::abs(particle.velocity.z)*.30F;
      particle.velocity.x*=.75F;
      particle.velocity.y*=.75F;
    }
    particle.spin+=dt*7.0F;
  }
  std::erase_if(m_particles,[](const Particle& particle) -> bool {return particle.lifetime<=0.0F;});
}

auto ParticleSystem::removeUnsupported(const engine::WorldRegistry& surfaces,engine::ObjectId support) -> void
{
  const auto group = m_attached.find( support );
  if ( group == m_attached.end() ) return;
  const auto found=surfaces.objects().find(support);
  engine::CompoundCollider probe{.shapes={{.halfExtent={.015F,.015F,.015F}}}};
  const auto removed = std::erase_if(
      group->second,
      [ & ]( const Decal& decal ) -> bool
      {
        if ( found == surfaces.objects().end() ) return true;
        const auto yaw = supportYaw( found->second );
        probe.position =
            found->second.position +
            rotateYaw( decal.position - decal.normal * .018F, yaw );
        const auto hits =
            engine::CollisionHandler::checkOverlap( surfaces, probe );
        return !std::ranges::any_of(
            hits,
            [ support ]( const engine::CollisionHit& hit ) -> bool
            {
              return hit.objectId == support;
            } );
      } );
  m_decalCount -= removed;
  m_surfaceCount -= removed;
  if ( group->second.empty() ) m_attached.erase( group );
}

auto ParticleSystem::draw( engine::RenderQueue& queue, const engine::WorldRegistry& surfaces,
                           float alpha, engine::ObjectId hiddenOwner ) const -> void
{
  const engine::IsoView view{ queue.camera(), queue.aspectRatio() };
  const auto drawMark = [ & ]( const Decal& decal, glm::vec3 position,
                               glm::vec3 normal ) -> void
  {
    if ( !view.overlaps( position, glm::vec3{ decal.size } ) ) return;
    const auto yaw=std::abs(normal.z)>.999F?decal.angle:std::atan2(normal.y,normal.x);
    const auto pitch=std::acos(std::clamp(normal.z,-1.0F,1.0F));
    queue.add(engine::Mesh::Quad,{.position=position,.scale={decal.size,decal.size*.76F,1},
      .rotationMaterial={yaw,pitch,0,decal.layer},.color={1,1,1,0}});
  };
  const auto bounds = view.queryHalf() + glm::vec3{ 1 };
  const auto low = floorCell( view.center() - bounds );
  const auto high = floorCell( view.center() + bounds );
  for ( int x = low.first; x <= high.first; ++x )
  {
    for ( int y = low.second; y <= high.second; ++y )
    {
      const auto group = m_floor.find( { x, y } );
      if ( group == m_floor.end() ) continue;
      for ( const auto& decal : group->second )
        drawMark( decal, decal.position, decal.normal );
    }
  }
  if ( !m_attached.empty() )
  {
    for ( const auto id : surfaces.candidates( view.center() - bounds,
                                               view.center() + bounds ) )
    {
      const auto group = m_attached.find( id );
      if ( group == m_attached.end() ) continue;
      const auto& object = surfaces.objects().at( id );
      const auto angle = supportYaw( object );
      for ( const auto& decal : group->second )
        drawMark( decal, object.position + rotateYaw( decal.position, angle ),
                  rotateYaw( decal.normal, angle ) );
    }
  }
  for (const auto& particle : m_particles)
  {
    if ( hiddenOwner != 0 && particle.owner == hiddenOwner ) continue;
    const auto position=particle.previous+(particle.position-particle.previous)*alpha;
    const auto size=particle.size;
    if ( !view.overlaps( position, glm::vec3{ size * 3.0F } ) ) continue;
    switch (particle.type)
    {
      case ParticleType::Blood:
      {
        const auto horizontal = std::sqrt( particle.velocity.x * particle.velocity.x +
                                           particle.velocity.y * particle.velocity.y );
        const auto speed = glm::length( particle.velocity );
        queue.add( engine::Mesh::Particle,
                   { .position = position,
                     .scale = { size * ( .65F + std::min( speed * .12F, 1.4F ) ),
                                size * .57F, size * .57F },
                     .rotationMaterial = {
                         std::atan2( particle.velocity.y, particle.velocity.x ),
                         -std::atan2( particle.velocity.z, horizontal ), 0, 37 },
                     .color = { .51F, .045F, .027F, 0 } } );
        break;
      }
      case ParticleType::Spark:
        queue.add(engine::Mesh::Box,{.position=position,.scale={size*2.7F,size,size},
          .rotationMaterial={particle.spin,particle.spin*.6F,0,4},.color={1,.47F,.08F,1.3F}});
        break;
      case ParticleType::Bone:
        queue.add( engine::Mesh::Particle,
                   { .position = position,
                     .scale = { size * 1.65F, size * .35F, size * .44F },
                     .rotationMaterial = { particle.spin, particle.spin * .8F,
                                           particle.spin * .5F, 17 },
                     .color = { .88F, .84F, .73F, 0 } } );
        break;
      case ParticleType::Debris:
        queue.add(
            engine::Mesh::Box,
            { .position = position,
              .scale = { size * ( .7F + std::fmod( particle.spin, 1.0F ) ),
                         size * .58F, size * .9F },
              .rotationMaterial = { particle.spin, particle.spin * .8F,
                                    particle.spin * .5F,
                                    particle.material == 29.0F
                                        ? 29.0F
                                        : particle.material + 40.0F },
              .color = { .90F, .81F, .67F, 0 } } );
        break;
      case ParticleType::Smoke:
      {
        const auto life=particle.lifetime/particle.duration;
        const auto span=size*(1.0F+(1.0F-life)*3.0F);
        const auto opacity=.27F*std::min(life*3.0F,(1.0F-life)*9.0F);
        queue.addTransparent({.position=position,.scale={span,span,1},.rotationMaterial={-pi*.25F,.815F,0,35},
          .color={.42F,.44F,.45F,opacity}});
        break;
      }
    }
  }
}

auto ParticleEmitter::setPose(glm::vec3 origin,float yaw) -> void
{
  m_position=m_attachment.worldPosition(origin,yaw);
}

auto ParticleEmitter::advance(ParticleSystem& system,float dt) -> void
{
  if (m_remaining>=0.0F)
  {
    dt=std::min(dt,m_remaining);
    m_remaining-=dt;
  }
  m_carry+=m_rate*dt;
  const auto count=static_cast<int>(m_carry);
  m_carry-=static_cast<float>(count);
  if (count>0) system.emit(m_type,m_position,count,1.0F,m_owner);
}

auto LightRegistry::clear() -> void
{
  m_index.clear();
  m_lights.clear();
}

auto LightRegistry::set(engine::ObjectId id,glm::vec3 position,float radius,glm::vec4 colorStrength) -> void
{
  const auto previous=m_lights.find(id);
  if (previous==m_lights.end() || previous->second.positionRadius.w!=radius)
  {
    m_index.insert({.id=id,.position=position,.shapes={{.halfExtent={radius,radius,radius}}}});
  }
  else if (glm::vec3{previous->second.positionRadius}!=position)
  {
    m_index.move(id,position);
  }
  m_lights.insert_or_assign(id,engine::Light{.positionRadius={position,radius},.colorStrength=colorStrength});
}

auto LightRegistry::erase(engine::ObjectId id) -> void
{
  m_index.erase(id);
  m_lights.erase(id);
}

auto LightRegistry::submit(engine::RenderQueue& queue,glm::vec3 cameraCenter) const -> std::size_t
{
  const engine::IsoView view{ cameraCenter, queue.aspectRatio() };
  const auto viewHalf = view.queryHalf();
  const auto minimum=cameraCenter-viewHalf;
  const auto maximum=cameraCenter+viewHalf;
  auto candidates=m_index.candidates(minimum,maximum);
  std::erase_if(candidates,[&](engine::ObjectId id) -> bool
  {
    const auto& light=m_lights.at(id);
    if (light.colorStrength.w<=0.0F) return true;
    const glm::vec3 position{light.positionRadius};
    return !view.reaches( position, light.positionRadius.w );
  });
  const auto score=[&](engine::ObjectId id) -> float
  {
    const auto& light=m_lights.at(id);
    return glm::length(glm::vec3{light.positionRadius}-cameraCenter)-light.positionRadius.w;
  };
  std::ranges::sort(candidates,[&](engine::ObjectId a,engine::ObjectId b) -> bool
    {return score(a)<score(b);});
  const auto count=std::min(candidates.size(),engine::maxPointLights);
  for (std::size_t i=0;i<count;++i) queue.lights().at(i)=m_lights.at(candidates.at(i));
  queue.setLightCount(count);
  return count;
}
} // namespace game
