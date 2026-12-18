#include "engine/CollisionHandler.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>

namespace engine
{
namespace
{
constexpr float cellSize=4.0F;
constexpr float epsilon=1.e-6F;
struct Box
{
  glm::vec3 center{};
  glm::vec3 half{};
  std::array<glm::vec3,3> axes{};
};
struct Bounds
{
  glm::vec3 minimum{std::numeric_limits<float>::max()};
  glm::vec3 maximum{std::numeric_limits<float>::lowest()};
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
auto bounds(const CompoundCollider& object,glm::vec3 delta={}) -> Bounds
{
  Bounds result;
  for (const auto& shape : object.shapes)
  {
    const auto box=makeBox(object,shape);
    const auto half=extent(box);
    result.minimum=glm::min(result.minimum,glm::min(box.center,box.center+delta)-half);
    result.maximum=glm::max(result.maximum,glm::max(box.center,box.center+delta)+half);
  }
  return result;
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

auto WorldRegistry::cells(glm::vec3 minimum,glm::vec3 maximum) -> std::vector<Cell>
{
  const auto lo=glm::floor(minimum/cellSize);
  const auto hi=glm::floor(maximum/cellSize);
  std::vector<Cell> result;
  for (int z=static_cast<int>(lo.z);z<=static_cast<int>(hi.z);++z)
    for (int y=static_cast<int>(lo.y);y<=static_cast<int>(hi.y);++y)
      for (int x=static_cast<int>(lo.x);x<=static_cast<int>(hi.x);++x)
        result.push_back({x,y,z});
  return result;
}
auto WorldRegistry::clear() -> void
{
  m_objects.clear();
  m_cells.clear();
  m_memberships.clear();
  m_groups.clear();
}
auto WorldRegistry::insert(CompoundCollider collider) -> void
{
  const auto id=collider.id;
  erase(id);
  if (collider.shapes.empty()) return;
  const auto area=bounds(collider);
  auto membership=cells(area.minimum,area.maximum);
  for (const auto& cell : membership) m_cells[cell].push_back(id);
  m_memberships.emplace(id,std::move(membership));
  m_objects.emplace(id,std::move(collider));
}
auto WorldRegistry::erase(ObjectId id) -> void
{
  const auto found=m_memberships.find(id);
  if (found==m_memberships.end()) return;
  for (const auto& cell : found->second)
  {
    auto entry=m_cells.find(cell);
    if (entry==m_cells.end()) continue;
    std::erase(entry->second,id);
    if (entry->second.empty()) m_cells.erase(entry);
  }
  m_memberships.erase(found);
  m_objects.erase(id);
}
auto WorldRegistry::eraseGroup( ObjectId owner ) -> void
{
  const auto group = m_groups.find( owner );
  if ( group == m_groups.end() ) return;
  for ( const auto id : group->second ) erase( id );
  m_groups.erase( group );
}

auto WorldRegistry::replaceGroup( ObjectId owner,
                                  std::vector<CompoundCollider> colliders ) -> void
{
  eraseGroup( owner );
  std::vector<ObjectId> members;
  members.reserve( colliders.size() );
  for ( auto& collider : colliders )
  {
    if ( collider.shapes.empty() ) continue;
    members.push_back( collider.id );
    insert( std::move( collider ) );
  }
  if ( !members.empty() ) m_groups.emplace( owner, std::move( members ) );
}

auto WorldRegistry::translateGroup( ObjectId owner, glm::vec3 delta ) -> void
{
  const auto group = m_groups.find( owner );
  if ( group == m_groups.end() ) return;
  for ( const auto id : group->second )
  {
    const auto object = m_objects.find( id );
    if ( object != m_objects.end() ) move( id, object->second.position + delta );
  }
}

auto WorldRegistry::move(ObjectId id,glm::vec3 position) -> void
{
  const auto found=m_objects.find(id);
  if (found==m_objects.end()) return;
  if (found->second.position==position) return;
  const auto delta=position-found->second.position;
  auto area=bounds(found->second);
  auto membership=cells(area.minimum+delta,area.maximum+delta);
  if (membership==m_memberships.at(id))
  {
    found->second.position=position;
    return;
  }
  auto object=found->second;
  object.position=position;
  insert(std::move(object));
}
auto WorldRegistry::candidates(glm::vec3 minimum,glm::vec3 maximum) const -> std::vector<ObjectId>
{
  std::set<ObjectId> unique;
  for (const auto& cell : cells(minimum,maximum))
  {
    const auto found=m_cells.find(cell);
    if (found!=m_cells.end()) unique.insert(found->second.begin(),found->second.end());
  }
  return {unique.begin(),unique.end()};
}
auto CollisionHandler::checkOverlap(const WorldRegistry& registry,const CompoundCollider& source) -> std::vector<CollisionHit>
{
  std::vector<CollisionHit> contacts;
  if (source.shapes.empty()) return contacts;
  const auto area=bounds(source);
  for (const auto id : registry.candidates(area.minimum,area.maximum))
  {
    if (id==source.id) continue;
    const auto& other=registry.objects().at(id);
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
          contacts.push_back({.objectId=id,.sourceShape=i,.targetShape=j,.type=type,.fraction=0.0F,.normal=normal});
        }
      }
    }
  }
  return contacts;
}
auto CollisionHandler::checkMovement(const WorldRegistry& registry,ObjectId id,glm::vec3 target) -> CollisionResult
{
  return checkMovement(registry,registry.objects().at(id),target);
}
auto CollisionHandler::checkMovement(const WorldRegistry& registry,const CompoundCollider& source,glm::vec3 target) -> CollisionResult
{
  CollisionResult result{.allowedPosition=target,.contacts={},.candidates=0,.shapeTests=0};
  if (source.shapes.empty()) return result;
  const auto delta=target-source.position;
  const auto area=bounds(source,delta);
  const auto ids=registry.candidates(area.minimum,area.maximum);
  float limit=1.0F;
  for (const auto id : ids)
  {
    if (id==source.id) continue;
    ++result.candidates;
    const auto& other=registry.objects().at(id);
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
        result.contacts.push_back({.objectId=id,.sourceShape=i,.targetShape=j,.type=type,
          .fraction=hit->fraction,.normal=hit->normal});
        if (type==CollisionType::Blocking) limit=std::min(limit,hit->fraction);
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
