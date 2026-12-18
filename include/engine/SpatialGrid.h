#pragma once

#include <array>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/vec3.hpp>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "engine/ObjectId.h"

namespace engine
{
struct SpatialBounds
{
  glm::vec3 minimum{};
  glm::vec3 maximum{};
};

// Spatial membership only. Entries contain IDs, bounds and occupied XYZ cells.
class SpatialGrid
{
public:
  auto clear() -> void
  {
    m_cells.clear();
    m_entries.clear();
  }

  auto set( ObjectId id, SpatialBounds bounds ) -> void
  {
    auto found = m_entries.find( id );
    if ( found != m_entries.end() &&
         glm::floor( found->second.bounds.minimum / cellSize ) == glm::floor( bounds.minimum / cellSize ) &&
         glm::floor( found->second.bounds.maximum / cellSize ) == glm::floor( bounds.maximum / cellSize ) )
    {
      found->second.bounds = bounds;
      return;
    }
    auto membership = cells( bounds.minimum, bounds.maximum );
    erase( id );
    for ( const auto& cell : membership ) m_cells[cell].push_back( id );
    m_entries.emplace( id, Entry{ .bounds = bounds, .cells = std::move( membership ) } );
  }

  auto erase( ObjectId id ) -> void
  {
    const auto found = m_entries.find( id );
    if ( found == m_entries.end() ) return;
    for ( const auto& cell : found->second.cells )
    {
      auto entry = m_cells.find( cell );
      if ( entry == m_cells.end() ) continue;
      std::erase( entry->second, id );
      if ( entry->second.empty() ) m_cells.erase( entry );
    }
    m_entries.erase( found );
  }

  auto translate( ObjectId id, glm::vec3 delta ) -> void
  {
    const auto* bounds = find( id );
    if ( !bounds || delta == glm::vec3{} ) return;
    set( id, { .minimum = bounds->minimum + delta, .maximum = bounds->maximum + delta } );
  }

  [[nodiscard]] auto find( ObjectId id ) const -> const SpatialBounds*
  {
    const auto entry = m_entries.find( id );
    return entry == m_entries.end() ? nullptr : &entry->second.bounds;
  }

  [[nodiscard]] auto candidates( glm::vec3 minimum, glm::vec3 maximum ) const
      -> std::vector<ObjectId>
  {
    std::set<ObjectId> unique;
    const auto low = glm::floor( minimum / cellSize );
    const auto high = glm::floor( maximum / cellSize );
    for ( int z = static_cast<int>( low.z ); z <= static_cast<int>( high.z ); ++z )
      for ( int y = static_cast<int>( low.y ); y <= static_cast<int>( high.y ); ++y )
      {
        auto entry = m_cells.lower_bound( { z, y, static_cast<int>( low.x ) } );
        while ( entry != m_cells.end() && entry->first[ 0 ] == z &&
                entry->first[ 1 ] == y && entry->first[ 2 ] <= static_cast<int>( high.x ) )
        {
          unique.insert( entry->second.begin(), entry->second.end() );
          ++entry;
        }
      }
    return { unique.begin(), unique.end() };
  }

  [[nodiscard]] auto size() const -> std::size_t { return m_entries.size(); }

private:
  // Ordered Z/Y/X keys let region queries skip unoccupied X ranges.
  using Cell = std::array<int, 3>;
  static constexpr float cellSize = 4.F;
  struct Entry
  {
    SpatialBounds bounds;
    std::vector<Cell> cells;
  };

  [[nodiscard]] static auto cells( glm::vec3 minimum, glm::vec3 maximum ) -> std::vector<Cell>
  {
    const auto low = glm::floor( minimum / cellSize );
    const auto high = glm::floor( maximum / cellSize );
    std::vector<Cell> result;
    for ( int z = static_cast<int>( low.z ); z <= static_cast<int>( high.z ); ++z )
      for ( int y = static_cast<int>( low.y ); y <= static_cast<int>( high.y ); ++y )
        for ( int x = static_cast<int>( low.x ); x <= static_cast<int>( high.x ); ++x )
          result.push_back( { z, y, x } );
    return result;
  }

  std::map<Cell, std::vector<ObjectId>> m_cells;
  std::map<ObjectId, Entry> m_entries;
};
}  // namespace engine
