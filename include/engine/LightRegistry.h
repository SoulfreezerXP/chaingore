#pragma once

#include <cstddef>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>

#include "engine/ObjectId.h"
#include "engine/SpatialGrid.h"
#include "engine/RenderQueue.h"

namespace engine
{
// Separate sparse spatial index over light influence bounds, not movement colliders.
class LightRegistry
{
public:
  auto clear() -> void;
  auto set(ObjectId id,glm::vec3 position,float radius,glm::vec4 colorStrength) -> void;
  auto erase(ObjectId id) -> void;
  [[nodiscard]] auto contains( ObjectId id ) const -> bool
  {
    return m_lights.contains( id );
  }
  [[nodiscard]] auto submit(RenderQueue& queue,glm::vec3 cameraCenter) const -> std::size_t;

private:
  SpatialGrid m_index;
  std::map<ObjectId,Light> m_lights;
};
}  // namespace engine
