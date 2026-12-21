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
        .m_minimum = {
            static_cast< int >( std::floor( bounds.m_minimum.z / cellSize ) ),
            static_cast< int >( std::floor( bounds.m_minimum.y / cellSize ) ),
            static_cast< int >( std::floor( bounds.m_minimum.x / cellSize ) ) },
        .m_maximum = {
            static_cast< int >( std::floor( bounds.m_maximum.z / cellSize ) ),
            static_cast< int >( std::floor( bounds.m_maximum.y / cellSize ) ),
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

      for ( int z = old->second.m_minimum[ 0 ];
            z <= old->second.m_maximum[ 0 ]; ++z )
        for ( int y = old->second.m_minimum[ 1 ];
              y <= old->second.m_maximum[ 1 ]; ++y )
          for ( int x = old->second.m_minimum[ 2 ];
                x <= old->second.m_maximum[ 2 ]; ++x )
          {
            const auto cell = m_cells.find( { z, y, x } );
            std::erase( cell->second, &entity );
            if ( cell->second.empty() )
              m_cells.erase( cell );
          }
    }

    for ( int z = range.m_minimum[ 0 ]; z <= range.m_maximum[ 0 ]; ++z )
      for ( int y = range.m_minimum[ 1 ]; y <= range.m_maximum[ 1 ]; ++y )
        for ( int x = range.m_minimum[ 2 ]; x <= range.m_maximum[ 2 ]; ++x )
          m_cells[{ z, y, x }].push_back( &entity );

    m_membership.insert_or_assign( entity.id(), range );
  }

  auto SpatialGrid::candidates( SpatialBounds bounds ) const
      -> std::vector< Entity* >
  {
    const auto range = cells( bounds );
    // An entity occupying several cells must be returned only once.
    std::map< EntityId, Entity* > unique;
    for ( int z = range.m_minimum[ 0 ]; z <= range.m_maximum[ 0 ]; ++z )
    {
      auto cell = m_cells.lower_bound(
          { z, range.m_minimum[ 1 ], range.m_minimum[ 2 ] } );
      while ( cell != m_cells.end() && cell->first[ 0 ] == z &&
              cell->first[ 1 ] <= range.m_maximum[ 1 ] )
      {
        const auto y = cell->first[ 1 ];
        if ( cell->first[ 2 ] < range.m_minimum[ 2 ] )
          cell = m_cells.lower_bound( { z, y, range.m_minimum[ 2 ] } );
        else if ( cell->first[ 2 ] > range.m_maximum[ 2 ] )
          cell = m_cells.lower_bound( { z, y + 1, range.m_minimum[ 2 ] } );
        else
        {
          for ( auto* entity : cell->second )
            unique.try_emplace( entity->id(), entity );
          ++cell;
        }
      }
    }

    std::vector< Entity* > result;
    result.reserve( unique.size() );
    for ( const auto& entry : unique )
      result.push_back( entry.second );
    return result;
  }
}  // namespace engine
