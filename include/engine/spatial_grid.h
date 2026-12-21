#pragma once

#include <array>
#include <map>
#include <vector>

#include "engine/entity.h"
#include "engine/spatial_bounds.h"

namespace engine
{
  // Sparse XYZ grid, non-owning. Level owns the entities.
  class SpatialGrid
  {
  public:
    auto set( Entity& entity, SpatialBounds bounds ) -> void;
    [[nodiscard]] auto candidates( SpatialBounds bounds ) const
        -> std::vector< Entity* >;

  private:
    // Z/Y/X ordering allows region queries to skip empty ranges.
    using Cell = std::array< int, 3 >;
    struct CellRange
    {
      Cell m_minimum;
      Cell m_maximum;
    };

    [[nodiscard]] static auto cells( SpatialBounds bounds ) -> CellRange;

    static constexpr float cellSize = 4.0F;
    std::map< Cell, std::vector< Entity* > > m_cells;
    std::map< EntityId, CellRange > m_membership;
  };
}  // namespace engine
