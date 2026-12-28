#include "level_registry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "collision_handler.h"
#include "engine/game/camera.h"
#include "engine/game/collidable.h"
#include "engine/game/entity.h"
#include "engine/game/filled_area.h"
#include "engine/game/group_entity.h"
#include "engine/game/light.h"
#include "engine/game/rectangle.h"
#include "engine/game/sprite.h"
#include "engine/game/text.h"

namespace engine::game
{
  namespace
  {
    auto rotationMatrix( glm::vec3 rotation ) -> glm::mat4
    {
      auto matrix = glm::rotate( glm::mat4{ 1.0F }, rotation.y,
                                 glm::vec3{ 0.0F, 1.0F, 0.0F } );
      matrix = glm::rotate( matrix, rotation.x, glm::vec3{ 1.0F, 0.0F, 0.0F } );
      return glm::rotate( matrix, rotation.z, glm::vec3{ 0.0F, 0.0F, 1.0F } );
    }

    auto geometryExtent( const Entity& entity ) -> glm::vec3
    {
      const auto half = glm::abs( entity.maxDimensions() ) * 0.5F;
      const auto rotation = rotationMatrix( entity.rotation() );
      return glm::abs( glm::vec3{ rotation[ 0 ] } ) * half.x +
             glm::abs( glm::vec3{ rotation[ 1 ] } ) * half.y +
             glm::abs( glm::vec3{ rotation[ 2 ] } ) * half.z;
    }

  }  // namespace

  auto LevelRegistry::regionFromExtrema( glm::vec3 minimum, glm::vec3 maximum ) -> SearchRegion
  {
    const auto dimensions = maximum - minimum;
    return SearchRegion{ .m_position = minimum + dimensions * 0.5F,
                         .m_dimensions = dimensions };
  }

  // Enclose the camera's view frustum within the occupied world height.
  // The eight corners and intersections of its twelve edges suffice.
  auto LevelRegistry::viewRegion( const Camera& camera, float aspectRatio,
                                  const SearchRegion& world ) -> std::optional< SearchRegion >
  {
    const auto inverse = glm::inverse( camera.projectionMatrix( aspectRatio ) *
                                       camera.viewMatrix() );
    const auto worldHalfHeight = world.m_dimensions.y * 0.5F;
    const auto bottom = world.m_position.y - worldHalfHeight;
    const auto top = world.m_position.y + worldHalfHeight;

    std::array< glm::vec3, 8 > corners{};
    glm::vec3 minimum{ 0.0F };
    glm::vec3 maximum{ 0.0F };
    bool hasPoints{ false };
    const auto include = [&]( glm::vec3 point ) -> void
    {
      if ( hasPoints )
      {
        minimum = glm::min( minimum, point );
        maximum = glm::max( maximum, point );
      }
      else
      {
        minimum = point;
        maximum = point;
        hasPoints = true;
      }
    };

    for ( std::size_t i = 0; i < corners.size(); ++i )
    {
      const auto point = inverse * glm::vec4{ ( i & 1U ) ? 1.0F : -1.0F,
                                             ( i & 2U ) ? 1.0F : -1.0F,
                                             ( i & 4U ) ? 1.0F : -1.0F, 1.0F };
      if ( point.w == 0.0F )
        return std::nullopt;

      corners[ i ] = glm::vec3{ point } / point.w;
      if ( corners[ i ].y >= bottom && corners[ i ].y <= top )
        include( corners[ i ] );
    }

    for ( std::size_t i = 0; i < corners.size(); ++i )
      for ( const auto bit : std::array< std::size_t, 3 >{ 1, 2, 4 } )
      {
        if ( ( i & bit ) != 0U )
          continue;

        const auto a = corners[ i ];
        const auto b = corners[ i | bit ];
        for ( const auto height : std::array{ bottom, top } )
          if ( ( a.y < height && b.y > height ) ||
               ( b.y < height && a.y > height ) )
            include( a + ( b - a ) * ( ( height - a.y ) / ( b.y - a.y ) ) );
      }

    if ( !hasPoints )
      return std::nullopt;

    return regionFromExtrema( minimum, maximum );
  }

  auto LevelRegistry::entryType( const Entity& entity ) -> LevelRegistryEntryType
  {
    if ( dynamic_cast< const Light* >( &entity ) )
      return LevelRegistryEntryType::Light;

    if ( dynamic_cast< const GroupEntity* >( &entity ) ||
         dynamic_cast< const Camera* >( &entity ) ||
         dynamic_cast< const FilledArea* >( &entity ) ||
         dynamic_cast< const Sprite* >( &entity ) ||
         dynamic_cast< const Rectangle* >( &entity ) ||
         dynamic_cast< const Text* >( &entity ) )
      return LevelRegistryEntryType::NonGeometry;

    return LevelRegistryEntryType::Geometry;
  }

  auto LevelRegistry::cell( glm::vec3 position ) -> Cell
  {
    const auto coordinate = []( float value ) -> int
    {
      const auto index = std::floor( static_cast< double >( value ) /
                                     static_cast< double >( cellSize ) );
      if ( !std::isfinite( index ) ||
           index < static_cast< double >( std::numeric_limits< int >::min() ) ||
           index >= static_cast< double >( std::numeric_limits< int >::max() ) )
        throw std::invalid_argument( "Position outside level registry range" );

      return static_cast< int >( index );
    };

    return { coordinate( position.x ), coordinate( position.y ),
             coordinate( position.z ) };
  }

  auto LevelRegistry::add( Entity& entity ) -> void
  {
    if ( m_indices.try_emplace( &entity, m_registrations.size() ).second )
      m_registrations.push_back( { .m_entity = &entity,
                                   .m_type = entryType( entity ),
                                   .m_cells = std::nullopt } );
    update( entity );
  }

  auto LevelRegistry::update( Entity& entity ) -> void
  {
    const auto index = m_indices.at( &entity );
    auto& registration = m_registrations[ index ];

    if ( entity.updatePolicy() == UpdatePolicy::Always )
      m_alwaysUpdatedEntities.insert( index );
    else
      m_alwaysUpdatedEntities.erase( index );

    std::optional< CellRange > range;
    if ( registration.m_type == LevelRegistryEntryType::Geometry )
    {
      const auto extent = geometryExtent( entity );
      range = CellRange{ .m_first = cell( entity.position() - extent ),
                         .m_last = cell( entity.position() + extent ) };
    }
    else if ( registration.m_type == LevelRegistryEntryType::Light )
    {
      const auto& light = static_cast< const Light& >( entity );
      if ( light.type() != LightType::Ambient && light.type() != LightType::Directional )
      {
        const glm::vec3 extent{ light.radius() };
        range = CellRange{ .m_first = cell( light.position() - extent ),
                           .m_last = cell( light.position() + extent ) };
      }
    }

    // Non-geometry entities and global lights remain visible independently of cells.
    if ( range )
      m_globalEntities.erase( index );
    else
      m_globalEntities.insert( index );

    // Collision shapes can extend outside the visible geometry. Keep the same
    // cell index conservative for both rendering and collision queries.
    if ( const auto* collidable = dynamic_cast< const Collidable* >( &entity );
         collidable && !collidable->collisionShapes().empty() )
    {
      const auto extent = CollisionHandler::collisionExtent( entity, *collidable );
      const auto first = cell( entity.position() - extent );
      const auto last = cell( entity.position() + extent );

      if ( range )
        for ( std::size_t axis = 0; axis < first.size(); ++axis )
        {
          range->m_first[ axis ] = std::min( range->m_first[ axis ], first[ axis ] );
          range->m_last[ axis ] = std::max( range->m_last[ axis ], last[ axis ] );
        }
      else
        range = CellRange{ .m_first = first, .m_last = last };
    }

    if ( ( !range && !registration.m_cells ) ||
         ( range && registration.m_cells && range->m_first == registration.m_cells->m_first &&
           range->m_last == registration.m_cells->m_last ) )
      return;

    removeCells( index );
    registration.m_cells = range;
    addCells( index );
  }

  auto LevelRegistry::removeCells( std::size_t index ) -> void
  {
    const auto& registration = m_registrations[ index ];
    if ( !registration.m_cells )
      return;

    const auto& [first, last] = *registration.m_cells;
    for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
      for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
        for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
        {
          const auto cellEntry = m_cells.find( Cell{ x, y, z } );
          std::erase( cellEntry->second, index );
          if ( cellEntry->second.empty() )
            m_cells.erase( cellEntry );
        }

    if ( registration.m_type == LevelRegistryEntryType::Geometry )
      for ( std::size_t axis = 0; axis < m_geometryAxes.size(); ++axis )
      {
        auto& endpoints = m_geometryAxes[ axis ];
        endpoints.erase( endpoints.find( first[ axis ] ) );
        endpoints.erase( endpoints.find( last[ axis ] ) );
      }
  }

  auto LevelRegistry::addCells( std::size_t index ) -> void
  {
    const auto& registration = m_registrations[ index ];
    if ( !registration.m_cells )
      return;

    const auto& [first, last] = *registration.m_cells;
    for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
      for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
        for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
          m_cells[ Cell{ x, y, z } ].push_back( index );

    if ( registration.m_type == LevelRegistryEntryType::Geometry )
      for ( std::size_t axis = 0; axis < m_geometryAxes.size(); ++axis )
      {
        m_geometryAxes[ axis ].insert( first[ axis ] );
        m_geometryAxes[ axis ].insert( last[ axis ] );
      }
  }

  auto LevelRegistry::geometryRegion() const -> std::optional< SearchRegion >
  {
    if ( m_geometryAxes[ 0 ].empty() )
      return std::nullopt;

    glm::vec3 minimum{ 0.0F };
    glm::vec3 maximum{ 0.0F };
    for ( std::size_t axis = 0; axis < m_geometryAxes.size(); ++axis )
    {
      const auto& endpoints = m_geometryAxes[ axis ];
      minimum[ static_cast< int >( axis ) ] =
          static_cast< float >( *endpoints.begin() ) * cellSize;
      maximum[ static_cast< int >( axis ) ] =
          ( static_cast< float >( *endpoints.rbegin() ) + 1.0F ) * cellSize;
    }

    return regionFromExtrema( minimum, maximum );
  }

  template < typename Visitor >
  auto LevelRegistry::visitCellCandidates( glm::vec3 position,
                                           glm::vec3 dimensions,
                                           Visitor visit,
                                           const CellRange* covered ) const -> void
  {
    if ( !std::isfinite( dimensions.x ) || !std::isfinite( dimensions.y ) ||
         !std::isfinite( dimensions.z ) ||
         dimensions.x < 0.0F || dimensions.y < 0.0F || dimensions.z < 0.0F )
      throw std::invalid_argument( "Query dimensions must be finite and non-negative" );

    const auto half = dimensions * 0.5F;
    const auto first = cell( position - half );
    const auto last = cell( position + half );
    const auto count =
        ( static_cast< double >( last[ 0 ] ) - static_cast< double >( first[ 0 ] ) + 1.0 ) *
        ( static_cast< double >( last[ 1 ] ) - static_cast< double >( first[ 1 ] ) + 1.0 ) *
        ( static_cast< double >( last[ 2 ] ) - static_cast< double >( first[ 2 ] ) + 1.0 );

    // Wide views spend more time on tree lookups and duplicate entries than
    // on range comparisons. Keep the sparse lookup for small local queries.
    constexpr double comparisonsPerLookup = 8.0;
    if ( count * comparisonsPerLookup > static_cast< double >( m_registrations.size() ) )
    {
      for ( std::size_t i = 0; i < m_registrations.size(); ++i )
      {
        const auto& cells = m_registrations[ i ].m_cells;
        if ( cells && cells->m_first[ 0 ] <= last[ 0 ] && cells->m_last[ 0 ] >= first[ 0 ] &&
             cells->m_first[ 1 ] <= last[ 1 ] && cells->m_last[ 1 ] >= first[ 1 ] &&
             cells->m_first[ 2 ] <= last[ 2 ] && cells->m_last[ 2 ] >= first[ 2 ] )
          visit( i );
      }
      return;
    }

    // A view query has already visited every entity in its own cells.
    // Exclude those cells when a shadow query extends the same selection.
    const auto visited = [ covered ]( const Cell& key ) -> bool
    {
      return covered &&
             covered->m_first[ 0 ] <= key[ 0 ] && key[ 0 ] <= covered->m_last[ 0 ] &&
             covered->m_first[ 1 ] <= key[ 1 ] && key[ 1 ] <= covered->m_last[ 1 ] &&
             covered->m_first[ 2 ] <= key[ 2 ] && key[ 2 ] <= covered->m_last[ 2 ];
    };

    // For large sparse ranges, visit occupied cells in the requested X interval.
    if ( count > static_cast< double >( m_cells.size() ) )
    {
      const auto minimum = std::numeric_limits< int >::min();
      for ( auto entry = m_cells.lower_bound( Cell{ first[ 0 ], minimum, minimum } );
            entry != m_cells.end() && entry->first[ 0 ] <= last[ 0 ]; ++entry )
      {
        const auto& key = entry->first;
        if ( key[ 1 ] >= first[ 1 ] && key[ 1 ] <= last[ 1 ] &&
             key[ 2 ] >= first[ 2 ] && key[ 2 ] <= last[ 2 ] && !visited( key ) )
          std::ranges::for_each( entry->second, visit );
      }
    }
    else
      for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
        for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
          for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
          {
            const Cell key{ x, y, z };
            if ( visited( key ) )
              continue;
            const auto entry = m_cells.find( key );
            if ( entry != m_cells.end() )
              std::ranges::for_each( entry->second, visit );
          }
  }

  auto LevelRegistry::query( glm::vec3 position, glm::vec3 dimensions ) const
      -> std::vector< LevelRegistryEntry >
  {
    // Local queries store only the indices visited in the selected cells.
    std::vector< std::size_t > indices;
    visitCellCandidates( position, dimensions,
                         [ &indices ]( std::size_t index ) -> void
                         {
                           indices.push_back( index );
                         } );
    if ( !std::ranges::is_sorted( indices ) )
      std::ranges::sort( indices );
    const auto unique = std::ranges::unique( indices );
    indices.erase( unique.begin(), unique.end() );

    std::vector< LevelRegistryEntry > result;
    result.reserve( indices.size() );
    for ( const auto index : indices )
    {
      const auto& entry = m_registrations[ index ];
      result.push_back(
          { .m_entity = entry.m_entity, .m_type = entry.m_type } );
    }
    return result;
  }

  auto LevelRegistry::includeShadowCasters(
      std::span< Entity* > candidates, std::span< const Light* const > lights,
      const SearchRegion& view, const SearchRegion& world ) const -> void
  {
    const auto half = view.m_dimensions * 0.5F;
    const CellRange covered{ .m_first = cell( view.m_position - half ),
                             .m_last = cell( view.m_position + half ) };
    for ( const auto* source : lights )
    {
      const auto& light = *source;
      if ( !light.isVisible() || !light.considersLightBlocking() ||
           light.intensity() == 0.0F || light.type() == LightType::Ambient ||
           ( light.type() != LightType::Directional && light.radius() <= 0.0F ) ||
           ( light.type() == LightType::Spot && light.openingAngle() <= 0.0F ) )
        continue;

      SearchRegion region{ .m_position = light.position(),
                           .m_dimensions = glm::vec3{ light.radius() * 2.0F } };
      if ( light.type() == LightType::Directional )
      {
        // Extend the view opposite the light direction, only as far as the world.
        const auto direction = glm::vec3{ rotationMatrix( light.rotation() )[ 2 ] };
        const auto worldHalf = world.m_dimensions * 0.5F;
        const auto viewHalf = view.m_dimensions * 0.5F;
        const auto worldMinimum = world.m_position - worldHalf;
        const auto worldMaximum = world.m_position + worldHalf;
        const auto viewMinimum = view.m_position - viewHalf;
        const auto viewMaximum = view.m_position + viewHalf;
        const auto distance = glm::length( glm::max(
            glm::abs( worldMinimum - viewMaximum ),
            glm::abs( worldMaximum - viewMinimum ) ) );
        const auto displacement = -direction * distance;
        const auto minimum = glm::max( worldMinimum,
            viewMinimum + glm::min( displacement, glm::vec3{ 0.0F } ) );
        const auto maximum = glm::min( worldMaximum,
            viewMaximum + glm::max( displacement, glm::vec3{ 0.0F } ) );

        if ( minimum.x > maximum.x || minimum.y > maximum.y || minimum.z > maximum.z )
          continue;

        region = regionFromExtrema( minimum, maximum );
      }

      visitCellCandidates(
          region.m_position, region.m_dimensions,
          [ this, candidates ]( std::size_t index ) -> void
          {
            auto* entity = m_registrations[ index ].m_entity;
            if ( !candidates[ index ] && entity->castsShadow() )
              candidates[ index ] = entity;
          }, &covered );
    }
  }

  auto LevelRegistry::viewCandidates( const Camera* camera, float aspectRatio,
                                      float padding ) const
      -> std::vector< Entity* >
  {
    const auto world = geometryRegion();
    auto view = camera && std::isfinite( aspectRatio ) && aspectRatio > 0.0F && world
                    ? viewRegion( *camera, aspectRatio, *world ) : std::nullopt;

    // The slot is both the duplicate check and the final registration order.
    // Leave gaps until the caller has merged its policy-specific entries.
    std::vector< Entity* > candidates( m_registrations.size() );
    if ( !view )
    {
      for ( std::size_t i = 0; i < m_registrations.size(); ++i )
        candidates[ i ] = m_registrations[ i ].m_entity;
      return candidates;
    }

    // Only lights in the original view can expand the shadow selection.
    std::vector< const Light* > lights;
    const auto include = [ & ]( std::size_t index ) -> void
    {
      if ( candidates[ index ] )
        return;
      const auto& entry = m_registrations[ index ];
      candidates[ index ] = entry.m_entity;
      if ( entry.m_type == LevelRegistryEntryType::Light )
        lights.push_back( static_cast< const Light* >( entry.m_entity ) );
    };
    std::ranges::for_each( m_globalEntities, include );
    const auto size = view->m_dimensions * padding;
    view->m_dimensions += glm::vec3{ size.x, 0.0F, size.z } * 2.0F;
    visitCellCandidates( view->m_position, view->m_dimensions, include );
    includeShadowCasters( candidates, lights, *view, *world );
    return candidates;
  }

  auto LevelRegistry::updateCandidates( const Camera* camera, float aspectRatio ) const
      -> std::vector< Entity* >
  {
    // Near includes half the visible world width and depth on each side.
    auto result = viewCandidates( camera, aspectRatio, 0.5F );
    for ( const auto index : m_alwaysUpdatedEntities )
      result[ index ] = m_registrations[ index ].m_entity;
    std::erase_if( result,
                   []( const Entity* entity ) -> bool
                   {
                     return !entity ||
                            entity->updatePolicy() == UpdatePolicy::Never;
                   } );

    // A following camera must update after its target.
    std::ranges::stable_partition( result, []( const Entity* entity ) -> bool
    {
      return dynamic_cast< const Camera* >( entity ) == nullptr;
    } );
    return result;
  }

  auto LevelRegistry::drawCandidates( const Camera* camera, float aspectRatio ) const
      -> std::vector< Entity* >
  {
    auto result = viewCandidates( camera, aspectRatio, 0.0F );
    std::erase( result, nullptr );
    return result;
  }
}  // namespace engine::game
