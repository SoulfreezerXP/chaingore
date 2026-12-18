#pragma once

#include <cstddef>
#include <glm/vec3.hpp>
#include <vector>

#include "engine/ObjectId.h"
#include "engine/SpatialGrid.h"

namespace engine
{
// One registration per root GameObject. GameLevel owns the actual objects.
class LevelRegistry
{
public:
  auto set( ObjectId id, SpatialBounds bounds ) -> void { m_grid.set( id, bounds ); }
  auto erase( ObjectId id ) -> void { m_grid.erase( id ); }
  auto translate( ObjectId id, glm::vec3 delta ) -> void { m_grid.translate( id, delta ); }
  [[nodiscard]] auto find( ObjectId id ) const -> const SpatialBounds* { return m_grid.find( id ); }
  [[nodiscard]] auto candidates( glm::vec3 minimum, glm::vec3 maximum ) const -> std::vector<ObjectId>
  {
    return m_grid.candidates( minimum, maximum );
  }
  [[nodiscard]] auto size() const -> std::size_t { return m_grid.size(); }

private:
  SpatialGrid m_grid;
};
}  // namespace engine
