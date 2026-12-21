#include "engine/spatial_grid.h"

#include <cmath>
#include <map>
#include <vector>

#include "engine/entity.h"
#include "engine/spatial_bounds.h"

namespace engine
{
  auto SpatialGrid::cells( SpatialBounds bounds ) -> CellRange
  {
    return {
        .m_minimum = { static_cast< int >( std::floor( bounds.m_minimum.z / cellSize ) ),
          static_cast< int >( std::floor( bounds.m_minimum.x / cellSize ) ) },
        .m_maximum = { static_cast< int >( std::floor( bounds.m_maximum.z / cellSize ) ),
          static_cast< int >( std::floor( bounds.m_maximum.x / cellSize ) ) } };
  }

  auto SpatialGrid::set( Entity& entity, SpatialBounds bounds ) -> void
  {
    const auto range = cells( bounds );
    const auto old = m_membership.find( entity.id() );
    if ( old != m_membership.end() )
    {
      if ( old->second.m_minimum == range.m_minimum &&
           old->second.m_maximum == range.m_maximum )
        return;

      for ( int z = old->second.m_minimum.first;
            z <= old->second.m_maximum.first; ++z )
        for ( int x = old->second.m_minimum.second;
              x <= old->second.m_maximum.second; ++x )
        {
          const auto cell = m_cells.find( { z, x } );
          std::erase( cell->second, &entity );
          if ( cell->second.empty() )
            m_cells.erase( cell );
        }
    }

    for ( int z = range.m_minimum.first; z <= range.m_maximum.first; ++z )
      for ( int x = range.m_minimum.second; x <= range.m_maximum.second; ++x )
        m_cells[{ z, x }].push_back( &entity );

    m_membership.insert_or_assign( entity.id(), range );
  }

  auto SpatialGrid::candidates( SpatialBounds bounds ) const
      -> std::vector< Entity* >
  {
    const auto range = cells( bounds );
    // An entity occupying several cells must be returned only once.
    std::map< EntityId, Entity* > unique;
    for ( int z = range.m_minimum.first; z <= range.m_maximum.first; ++z )
    {
      auto cell = m_cells.lower_bound( { z, range.m_minimum.second } );
      while ( cell != m_cells.end() && cell->first.first == z &&
              cell->first.second <= range.m_maximum.second )
      {
        for ( auto* entity : cell->second )
          unique.try_emplace( entity->id(), entity );
        ++cell;
      }
    }

    std::vector< Entity* > result;
    result.reserve( unique.size() );
    for ( const auto& entry : unique )
      result.push_back( entry.second );
    return result;
  }
}  // namespace engine
