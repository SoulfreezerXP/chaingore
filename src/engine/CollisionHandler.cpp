#include "engine/CollisionHandler.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>

#include "engine/GameLevel.h"
#include "engine/GameObject.h"
#include "engine/LevelRegistry.h"
#include "engine/ObjectId.h"
#include "engine/SpatialGrid.h"
#include <vector>

#include <glm/geometric.hpp>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>

namespace engine
{
namespace
{
constexpr float epsilon=1.e-6F;
struct Box
{
  glm::vec3 center{};
  glm::vec3 half{};
  std::array<glm::vec3,3> axes{};
};
auto makeBox(const CompoundCollider& object,const CollisionShape& shape) -> Box
{
  const auto cy=std::cos(shape.rotation.x);
  const auto sy=std::sin(shape.rotation.x);
  const auto cp=std::cos(shape.rotation.y);
  const auto sp=std::sin(shape.rotation.y);
  const auto cr=std::cos(shape.rotation.z);
  const auto sr=std::sin(shape.rotation.z);
  return {.center=object.position+shape.offset,.half=shape.halfExtent,
    .axes={glm::vec3{cy*cp,sy*cp,-sp},
           glm::vec3{cy*sp*sr-sy*cr,sy*sp*sr+cy*cr,cp*sr},
           glm::vec3{cy*sp*cr+sy*sr,sy*sp*cr-cy*sr,cp*cr}}};
}
auto extent(const Box& box) -> glm::vec3
{
  return glm::abs(box.axes[0])*box.half.x+glm::abs(box.axes[1])*box.half.y+glm::abs(box.axes[2])*box.half.z;
}
auto sweptBounds(const CompoundCollider& object,glm::vec3 delta={}) -> SpatialBounds
{
  SpatialBounds result{ .minimum = glm::vec3{std::numeric_limits<float>::max()},
                        .maximum = glm::vec3{std::numeric_limits<float>::lowest()} };
  for (const auto& shape : object.shapes)
  {
    const auto box=makeBox(object,shape);
    const auto half=extent(box);
    result.minimum=glm::min(result.minimum,glm::min(box.center,box.center+delta)-half);
    result.maximum=glm::max(result.maximum,glm::max(box.center,box.center+delta)+half);
  }
  return result;
}
auto intersects( SpatialBounds a, SpatialBounds b ) -> bool
{
  return a.minimum.x <= b.maximum.x && a.maximum.x >= b.minimum.x &&
         a.minimum.y <= b.maximum.y && a.maximum.y >= b.minimum.y &&
         a.minimum.z <= b.maximum.z && a.maximum.z >= b.minimum.z;
}
auto radius(const Box& box,glm::vec3 axis) -> float
{
  return std::abs(glm::dot(box.axes[0],axis))*box.half.x+
    std::abs(glm::dot(box.axes[1],axis))*box.half.y+
    std::abs(glm::dot(box.axes[2],axis))*box.half.z;
}
struct Sweep
{
  float fraction{};
  glm::vec3 normal{};
};
auto separatingAxes(const Box& a,const Box& b) -> std::array<glm::vec3,15>
{
  std::array<glm::vec3,15> axes{};
  std::ranges::copy(a.axes,axes.begin());
  std::ranges::copy(b.axes,axes.begin()+3);
  std::size_t index=6;
  for (const auto& x : a.axes)
  {
    for (const auto& y : b.axes) axes.at(index++)=glm::cross(x,y);
  }
  return axes;
}
auto sweep(const Box& a,const Box& b,glm::vec3 delta) -> std::optional<Sweep>
{
  const auto axes=separatingAxes(a,b);
  float entry=-std::numeric_limits<float>::infinity();
  float exit=std::numeric_limits<float>::infinity();
  glm::vec3 normal{};
  float depth=std::numeric_limits<float>::max();
  glm::vec3 separation{};
  for (auto axis : axes)
  {
    const auto length=glm::length(axis);
    if (length<epsilon) continue;
    axis/=length;
    const auto d=glm::dot(a.center-b.center,axis);
    const auto v=glm::dot(delta,axis);
    const auto r=radius(a,axis)+radius(b,axis);
    const auto penetration=r-std::abs(d);
    if (penetration<depth)
    {
      depth=penetration;
      separation=d>=0.0F?axis:-axis;
    }
    if (std::abs(v)<epsilon)
    {
      if (std::abs(d)>=r-epsilon) return std::nullopt;
      continue;
    }
    const auto t1=(-r-d)/v;
    const auto t2=(r-d)/v;
    const auto first=std::min(t1,t2);
    if (first>entry)
    {
      entry=first;
      normal=v>0.0F?-axis:axis;
    }
    exit=std::min(exit,std::max(t1,t2));
    if (entry>exit) return std::nullopt;
  }
  if (exit<0.0F||entry>1.0F) return std::nullopt;
  // Initial overlaps can escape; resting or separating motion must not snag.
  if (entry<0.0F)
  {
    if (glm::dot(delta,separation)>=-epsilon) return std::nullopt;
    return Sweep{.fraction=0.0F,.normal=separation};
  }
  if (glm::dot(delta,normal)>=-epsilon) return std::nullopt;
  return Sweep{.fraction=entry,.normal=normal};
}
} // namespace

auto CollisionHandler::bounds( const CompoundCollider& collider ) -> SpatialBounds
{
  if ( collider.shapes.empty() )
    return { .minimum = collider.position, .maximum = collider.position };
  return sweptBounds( collider );
}

auto CollisionHandler::colliders( ObjectId id, CollisionQuery query ) const
    -> std::vector<CompoundCollider>
{
  if ( !m_registry.find( id ) ) return {};
  const auto& object = m_level.object( id );
  if ( query == CollisionQuery::Damage )
  {
    auto collider = object.damageCollider();
    if ( !collider || collider->shapes.empty() ) return {};
    std::vector<CompoundCollider> result;
    result.push_back( std::move( *collider ) );
    return result;
  }
  if ( !object.collisionEnabled() ) return {};
  auto result = object.worldColliders();
  if ( !result ) return {};
  return std::move( *result );
}

auto CollisionHandler::find( ObjectId id, CollisionQuery query ) const
    -> std::optional<CompoundCollider>
{
  if ( !m_registry.find( id ) ) return {};
  const auto& object = m_level.object( id );
  if ( query == CollisionQuery::Movement && !object.collisionEnabled() ) return {};
  auto collider = query == CollisionQuery::Damage ? object.damageCollider()
      : object.collisionInWorld( object.localTransform() );
  if ( !collider || collider->shapes.empty() ) return {};
  return collider;
}

auto CollisionHandler::nearby( glm::vec3 minimum, glm::vec3 maximum, CollisionQuery query ) const
    -> std::vector<ObjectId>
{
  auto ids = m_registry.candidates( minimum, maximum );
  std::erase_if( ids, [ & ]( ObjectId id ) -> bool
  {
    const auto& object = m_level.object( id );
    return query == CollisionQuery::Damage ? !object.damageQueryable()
                                           : !object.collisionEnabled();
  } );
  return ids;
}

auto CollisionHandler::checkOverlap( const CompoundCollider& source, CollisionQuery query ) const -> std::vector<CollisionHit>
{
  std::vector<CollisionHit> contacts;
  if (source.shapes.empty()) return contacts;
  const auto area=sweptBounds(source);
  for (const auto owner : nearby(area.minimum,area.maximum,query))
  {
    if (owner==source.id) continue;
    for (const auto& other : colliders(owner,query))
    {
    if (other.id==source.id || !intersects(area,sweptBounds(other))) continue;
    for (std::size_t i=0;i<source.shapes.size();++i)
    {
      const auto& moving=source.shapes.at(i);
      if (moving.type==CollisionType::IgnoredByMovement) continue;
      const auto a=makeBox(source,moving);
      for (std::size_t j=0;j<other.shapes.size();++j)
      {
        const auto& fixed=other.shapes.at(j);
        if (fixed.type==CollisionType::IgnoredByMovement) continue;
        const auto b=makeBox(other,fixed);
        bool overlap=true;
        float depth=std::numeric_limits<float>::max();
        glm::vec3 normal{};
        for (auto axis : separatingAxes(a,b))
        {
          const auto length=glm::length(axis);
          if (length<epsilon) continue;
          axis/=length;
          const auto d=glm::dot(a.center-b.center,axis);
          const auto penetration=radius(a,axis)+radius(b,axis)-std::abs(d);
          if (penetration<=epsilon) { overlap=false; break; }
          if (penetration<depth) { depth=penetration; normal=d>=0.0F?axis:-axis; }
        }
        if (overlap)
        {
          const auto type=moving.type==CollisionType::Blocking&&fixed.type==CollisionType::Blocking?
            CollisionType::Blocking:CollisionType::NonBlocking;
          contacts.push_back({.objectId=other.id,.sourceShape=i,.targetShape=j,.type=type,.fraction=0.0F,.normal=normal});
        }
      }
    }
  }
  }
  return contacts;
}
auto CollisionHandler::checkMovement( const CompoundCollider& source, glm::vec3 target, CollisionQuery query ) const -> CollisionResult
{
  CollisionResult result{.allowedPosition=target,.contacts={},.candidates=0,.shapeTests=0};
  if (source.shapes.empty()) return result;
  const auto delta=target-source.position;
  const auto area=sweptBounds(source,delta);
  const auto ids=nearby(area.minimum,area.maximum,query);
  float limit=1.0F;
  for (const auto owner : ids)
  {
    if (owner==source.id) continue;
    for (const auto& other : colliders(owner,query))
    {
    if (other.id==source.id || !intersects(area,sweptBounds(other))) continue;
    ++result.candidates;
    for (std::size_t i=0;i<source.shapes.size();++i)
    {
      const auto& moving=source.shapes.at(i);
      if (moving.type==CollisionType::IgnoredByMovement) continue;
      const auto a=makeBox(source,moving);
      for (std::size_t j=0;j<other.shapes.size();++j)
      {
        const auto& fixed=other.shapes.at(j);
        if (fixed.type==CollisionType::IgnoredByMovement) continue;
        ++result.shapeTests;
        const auto hit=sweep(a,makeBox(other,fixed),delta);
        if (!hit) continue;
        const auto type=moving.type==CollisionType::Blocking&&fixed.type==CollisionType::Blocking?
          CollisionType::Blocking:CollisionType::NonBlocking;
        result.contacts.push_back({.objectId=other.id,.sourceShape=i,.targetShape=j,.type=type,
          .fraction=hit->fraction,.normal=hit->normal});
        if (type==CollisionType::Blocking) limit=std::min(limit,hit->fraction);
      }
    }
  }
  }
  std::erase_if(result.contacts,[limit](const CollisionHit& hit) -> bool {return hit.fraction>limit+epsilon;});
  std::ranges::sort(result.contacts,{},&CollisionHit::fraction);
  const auto distance=glm::length(delta);
  const auto fraction=limit<1.0F&&distance>epsilon?std::max(0.0F,limit-.001F/distance):limit;
  result.allowedPosition=source.position+delta*fraction;
  return result;
}
} // namespace engine
