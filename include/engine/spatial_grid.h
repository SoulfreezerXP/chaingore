#pragma once

#include <map>
#include <utility>
#include <vector>

#include "engine/entity.h"
#include "engine/spatial_bounds.h"

namespace engine
{
  // Sparse XZ grid, non-owning. Level owns the entities.
  class SpatialGrid
  {
  public:
    auto set( Entity& entity, SpatialBounds bounds ) -> void;
    [[nodiscard]] auto candidates( SpatialBounds bounds ) const
        -> std::vector< Entity* >;

  private:
    // Z first, so queries can skip empty X ranges.
    using Cell = std::pair< int, int >;
    struct CellRange
    {
      Cell m_minimum;
      Cell m_maximum;
      auto operator==( const CellRange& ) const -> bool = default;
    };

    [[nodiscard]] static auto cells( SpatialBounds bounds ) -> CellRange;

    static constexpr float cellSize = 32.0F;
    std::map< Cell, std::vector< Entity* > > m_cells;
    std::map< EntityId, CellRange > m_membership;
  };
}  // namespace engine
