#include "engine/LightRegistry.h"

#include <algorithm>
#include <cstddef>
#include <vector>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>

#include "engine/ObjectId.h"
#include "engine/SpatialGrid.h"
#include "engine/Camera3D.h"
#include "engine/RenderQueue.h"

namespace engine
{
auto LightRegistry::clear() -> void
{
  m_index.clear();
  m_lights.clear();
}

auto LightRegistry::set(ObjectId id,glm::vec3 position,float radius,glm::vec4 colorStrength) -> void
{
  const auto previous=m_lights.find(id);
  if (previous==m_lights.end() || previous->second.positionRadius.w!=radius)
  {
    m_index.set( id, { .minimum = position - glm::vec3{ radius },
                       .maximum = position + glm::vec3{ radius } } );
  }
  else if (glm::vec3{previous->second.positionRadius}!=position)
  {
    m_index.translate( id, position - glm::vec3{ previous->second.positionRadius } );
  }
  m_lights.insert_or_assign(id,Light{.positionRadius={position,radius},.colorStrength=colorStrength});
}

auto LightRegistry::erase(ObjectId id) -> void
{
  m_index.erase(id);
  m_lights.erase(id);
}

auto LightRegistry::submit(RenderQueue& queue,glm::vec3 cameraCenter) const -> std::size_t
{
  auto camera = queue.camera();
  camera.target = cameraCenter;
  const CameraView view{ camera, queue.aspectRatio() };
  const auto viewHalf = view.queryHalf();
  const auto minimum=cameraCenter-viewHalf;
  const auto maximum=cameraCenter+viewHalf;
  auto candidates=m_index.candidates(minimum,maximum);
  std::erase_if(candidates,[&](ObjectId id) -> bool
  {
    const auto& light=m_lights.at(id);
    if (light.colorStrength.w<=0.0F) return true;
    const glm::vec3 position{light.positionRadius};
    return !view.reaches( position, light.positionRadius.w );
  });
  const auto score=[&](ObjectId id) -> float
  {
    const auto& light=m_lights.at(id);
    return glm::length(glm::vec3{light.positionRadius}-cameraCenter)-light.positionRadius.w;
  };
  std::ranges::sort(candidates,[&](ObjectId a,ObjectId b) -> bool
    {return score(a)<score(b);});
  const auto count=std::min(candidates.size(),maxPointLights);
  for (std::size_t i=0;i<count;++i) queue.lights().at(i)=m_lights.at(candidates.at(i));
  queue.setLightCount(count);
  return count;
}
}  // namespace engine
