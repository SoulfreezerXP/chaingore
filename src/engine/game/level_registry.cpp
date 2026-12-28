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
#include <stdexcept>
#include <unordered_set>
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
    m_registrations.emplace( &entity, EntityRegistration{ .m_type = entryType( entity ),
                                                         .m_order = m_registrations.size(),
                                                         .m_cells = std::nullopt } );
    update( entity );
  }

  auto LevelRegistry::update( Entity& entity ) -> void
  {
    auto& registration = m_registrations.at( &entity );

    if ( entity.updatePolicy() == UpdatePolicy::Always )
      m_alwaysUpdatedEntities.insert( &entity );
    else
      m_alwaysUpdatedEntities.erase( &entity );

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
      m_globalEntities.erase( &entity );
    else
      m_globalEntities.insert( &entity );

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

    removeCells( entity, registration );
    registration.m_cells = range;
    addCells( entity, registration );
  }

  auto LevelRegistry::removeCells( Entity& entity, const EntityRegistration& registration ) -> void
  {
    if ( !registration.m_cells )
      return;

    const auto& [first, last] = *registration.m_cells;
    for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
      for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
        for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
        {
          const auto cellEntry = m_cells.find( Cell{ x, y, z } );
          std::erase( cellEntry->second, &entity );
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

  auto LevelRegistry::addCells( Entity& entity, const EntityRegistration& registration ) -> void
  {
    if ( !registration.m_cells )
      return;

    const auto& [first, last] = *registration.m_cells;
    for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
      for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
        for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
          m_cells[ Cell{ x, y, z } ].push_back( &entity );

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

  auto LevelRegistry::collectCellCandidates(
      glm::vec3 position, glm::vec3 dimensions,
      std::unordered_set< Entity* >& candidates ) const -> void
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
      for ( const auto& [ entity, registration ] : m_registrations )
      {
        const auto& cells = registration.m_cells;
        if ( cells && cells->m_first[ 0 ] <= last[ 0 ] && cells->m_last[ 0 ] >= first[ 0 ] &&
             cells->m_first[ 1 ] <= last[ 1 ] && cells->m_last[ 1 ] >= first[ 1 ] &&
             cells->m_first[ 2 ] <= last[ 2 ] && cells->m_last[ 2 ] >= first[ 2 ] )
          candidates.insert( entity );
      }
      return;
    }

    // For large sparse ranges, visit occupied cells in the requested X interval.
    if ( count > static_cast< double >( m_cells.size() ) )
    {
      const auto minimum = std::numeric_limits< int >::min();
      for ( auto entry = m_cells.lower_bound( Cell{ first[ 0 ], minimum, minimum } );
            entry != m_cells.end() && entry->first[ 0 ] <= last[ 0 ]; ++entry )
      {
        const auto& key = entry->first;
        if ( key[ 1 ] >= first[ 1 ] && key[ 1 ] <= last[ 1 ] &&
             key[ 2 ] >= first[ 2 ] && key[ 2 ] <= last[ 2 ] )
          candidates.insert( entry->second.begin(), entry->second.end() );
      }
    }
    else
      for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
        for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
          for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
          {
            const auto entry = m_cells.find( Cell{ x, y, z } );
            if ( entry != m_cells.end() )
              candidates.insert( entry->second.begin(), entry->second.end() );
          }
  }

  auto LevelRegistry::query( glm::vec3 position, glm::vec3 dimensions ) const
      -> std::vector< LevelRegistryEntry >
  {
    std::unordered_set< Entity* > candidates;
    collectCellCandidates( position, dimensions, candidates );
    std::vector< LevelRegistryEntry > result;
    result.reserve( candidates.size() );
    for ( auto* entity : ordered( candidates ) )
      result.push_back( LevelRegistryEntry{ .m_entity = entity,
                                            .m_type = m_registrations.at( entity ).m_type } );

    return result;
  }

  auto LevelRegistry::includeShadowCasters( std::unordered_set< Entity* >& candidates,
                                            const SearchRegion& view, const SearchRegion& world ) const -> void
  {
    // Collect casters separately so inserting them cannot invalidate iteration.
    std::unordered_set< Entity* > casters;
    for ( auto* entity : candidates )
    {
      if ( m_registrations.at( entity ).m_type != LevelRegistryEntryType::Light )
        continue;

      const auto& light = static_cast< const Light& >( *entity );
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

      collectCellCandidates( region.m_position, region.m_dimensions, casters );
    }

    std::erase_if( casters,
                   []( const Entity* entity ) -> bool
                   {
                     return !entity->castsShadow();
                   } );
    candidates.merge( casters );
  }

  auto LevelRegistry::viewCandidates( const Camera* camera, float aspectRatio,
                                       float padding ) const -> std::unordered_set< Entity* >
  {
    const auto world = geometryRegion();
    auto view = camera && std::isfinite( aspectRatio ) && aspectRatio > 0.0F && world
                    ? viewRegion( *camera, aspectRatio, *world ) : std::nullopt;

    auto candidates = m_globalEntities;
    if ( !view )
    {
      // Without a usable camera region, retain the previous unculled behavior.
      for ( const auto& entry : m_registrations )
        candidates.insert( entry.first );

      return candidates;
    }

    const auto size = view->m_dimensions * padding;
    view->m_dimensions += glm::vec3{ size.x, 0.0F, size.z } * 2.0F;
    // Merge spatial queries before sorting the final update or draw list.
    collectCellCandidates( view->m_position, view->m_dimensions, candidates );
    includeShadowCasters( candidates, *view, *world );
    return candidates;
  }

  auto LevelRegistry::ordered( const std::unordered_set< Entity* >& candidates ) const
      -> std::vector< Entity* >
  {
    // Registration order is a dense index. Large selections can be placed
    // directly without two hash lookups for every comparison in a sort.
    if ( candidates.size() > m_registrations.size() / 16 )
    {
      std::vector< Entity* > result( m_registrations.size() );
      for ( auto* entity : candidates )
        result[ m_registrations.at( entity ).m_order ] = entity;
      std::erase( result, nullptr );
      return result;
    }

    std::vector< Entity* > result( candidates.begin(), candidates.end() );
    std::ranges::sort( result, [this]( Entity* a, Entity* b ) -> bool
    {
      return m_registrations.at( a ).m_order < m_registrations.at( b ).m_order;
    } );
    return result;
  }

  auto LevelRegistry::updateCandidates( const Camera* camera, float aspectRatio ) const
      -> std::vector< Entity* >
  {
    // Near includes half the visible world width and depth on each side.
    auto candidates = viewCandidates( camera, aspectRatio, 0.5F );
    candidates.insert( m_alwaysUpdatedEntities.begin(),
                       m_alwaysUpdatedEntities.end() );
    std::erase_if( candidates,
                   []( const Entity* entity ) -> bool
                   {
                     return entity->updatePolicy() == UpdatePolicy::Never;
                   } );

    // A following camera must update after its target.
    auto result = ordered( candidates );
    std::ranges::stable_partition( result, []( const Entity* entity ) -> bool
    {
      return dynamic_cast< const Camera* >( entity ) == nullptr;
    } );
    return result;
  }

  auto LevelRegistry::drawCandidates( const Camera* camera, float aspectRatio ) const
      -> std::vector< Entity* >
  {
    return ordered( viewCandidates( camera, aspectRatio, 0.0F ) );
  }
}  // namespace engine::game
