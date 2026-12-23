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

#include "engine/game/camera.h"
#include "engine/game/entity.h"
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
      const auto half = glm::abs( entity.dimensions() ) * 0.5F;
      const auto rotation = rotationMatrix( entity.rotation() );
      return glm::abs( glm::vec3{ rotation[ 0 ] } ) * half.x +
             glm::abs( glm::vec3{ rotation[ 1 ] } ) * half.y +
             glm::abs( glm::vec3{ rotation[ 2 ] } ) * half.z;
    }

    // Enclose the camera's view frustum within the occupied world height.
    // The eight corners and intersections of its twelve edges suffice.
    auto viewBounds( const Camera& camera, float aspectRatio,
                     const LevelRegistry::Bounds& world )
        -> std::optional< LevelRegistry::Bounds >
    {
      const auto inverse = glm::inverse( camera.projectionMatrix( aspectRatio ) *
                                         camera.viewMatrix() );
      std::array< glm::vec3, 8 > corners{};
      std::optional< LevelRegistry::Bounds > bounds;
      const auto include = [&]( glm::vec3 point ) -> void
      {
        if ( bounds )
        {
          bounds->m_minimum = glm::min( bounds->m_minimum, point );
          bounds->m_maximum = glm::max( bounds->m_maximum, point );
        }
        else
          bounds = LevelRegistry::Bounds{ .m_minimum = point, .m_maximum = point };
      };

      for ( std::size_t i = 0; i < corners.size(); ++i )
      {
        const auto point = inverse * glm::vec4{ ( i & 1U ) ? 1.0F : -1.0F,
                                               ( i & 2U ) ? 1.0F : -1.0F,
                                               ( i & 4U ) ? 1.0F : -1.0F, 1.0F };
        if ( point.w == 0.0F )
          return std::nullopt;

        corners[ i ] = glm::vec3{ point } / point.w;
        if ( corners[ i ].y >= world.m_minimum.y &&
             corners[ i ].y <= world.m_maximum.y )
          include( corners[ i ] );
      }

      for ( std::size_t i = 0; i < corners.size(); ++i )
        for ( const auto bit : std::array< std::size_t, 3 >{ 1, 2, 4 } )
        {
          if ( ( i & bit ) != 0U )
            continue;

          const auto a = corners[ i ];
          const auto b = corners[ i | bit ];
          for ( const auto height : std::array{ world.m_minimum.y, world.m_maximum.y } )
            if ( ( a.y < height && b.y > height ) ||
                 ( b.y < height && a.y > height ) )
              include( a + ( b - a ) * ( ( height - a.y ) / ( b.y - a.y ) ) );
        }

      return bounds;
    }
  }  // namespace

  auto LevelRegistry::entryType( const Entity& entity ) -> LevelRegistryEntryType
  {
    if ( dynamic_cast< const Light* >( &entity ) )
      return LevelRegistryEntryType::Light;

    if ( dynamic_cast< const Camera* >( &entity ) ||
         dynamic_cast< const Sprite* >( &entity ) ||
         dynamic_cast< const Rectangle* >( &entity ) ||
         dynamic_cast< const Text* >( &entity ) )
      return LevelRegistryEntryType::NonSpatial;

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
    m_entries.emplace( &entity, Entry{ .m_type = entryType( entity ),
                                      .m_order = m_entries.size(),
                                      .m_cells = std::nullopt } );
    update( entity );
  }

  auto LevelRegistry::update( Entity& entity ) -> void
  {
    auto& entry = m_entries.at( &entity );

    if ( entity.updatePolicy() == UpdatePolicy::Always )
      m_always.insert( &entity );
    else
      m_always.erase( &entity );

    std::optional< CellRange > range;
    if ( entry.m_type == LevelRegistryEntryType::Geometry )
    {
      const auto extent = geometryExtent( entity );
      range = CellRange{ .m_first = cell( entity.position() - extent ),
                         .m_last = cell( entity.position() + extent ) };
    }
    else if ( entry.m_type == LevelRegistryEntryType::Light )
    {
      const auto& light = static_cast< const Light& >( entity );
      if ( light.type() != LightType::Ambient && light.type() != LightType::Directional )
      {
        const glm::vec3 extent{ light.radius() };
        range = CellRange{ .m_first = cell( light.position() - extent ),
                           .m_last = cell( light.position() + extent ) };
      }
    }

    if ( range )
      m_global.erase( &entity );
    else
      m_global.insert( &entity );

    if ( ( !range && !entry.m_cells ) ||
         ( range && entry.m_cells && range->m_first == entry.m_cells->m_first &&
           range->m_last == entry.m_cells->m_last ) )
      return;

    removeCells( entity, entry );
    entry.m_cells = range;
    addCells( entity, entry );
  }

  auto LevelRegistry::removeCells( Entity& entity, const Entry& entry ) -> void
  {
    if ( !entry.m_cells )
      return;

    const auto& [first, last] = *entry.m_cells;
    for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
      for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
        for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
        {
          const auto cellEntry = m_cells.find( Cell{ x, y, z } );
          std::erase( cellEntry->second, &entity );
          if ( cellEntry->second.empty() )
            m_cells.erase( cellEntry );
        }

    if ( entry.m_type == LevelRegistryEntryType::Geometry )
      for ( std::size_t axis = 0; axis < m_geometryAxes.size(); ++axis )
      {
        auto& endpoints = m_geometryAxes[ axis ];
        endpoints.erase( endpoints.find( first[ axis ] ) );
        endpoints.erase( endpoints.find( last[ axis ] ) );
      }
  }

  auto LevelRegistry::addCells( Entity& entity, const Entry& entry ) -> void
  {
    if ( !entry.m_cells )
      return;

    const auto& [first, last] = *entry.m_cells;
    for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
      for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
        for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
          m_cells[ Cell{ x, y, z } ].push_back( &entity );

    if ( entry.m_type == LevelRegistryEntryType::Geometry )
      for ( std::size_t axis = 0; axis < m_geometryAxes.size(); ++axis )
      {
        m_geometryAxes[ axis ].insert( first[ axis ] );
        m_geometryAxes[ axis ].insert( last[ axis ] );
      }
  }

  auto LevelRegistry::geometryBounds() const -> std::optional< Bounds >
  {
    if ( m_geometryAxes[ 0 ].empty() )
      return std::nullopt;

    Bounds bounds{};
    for ( std::size_t axis = 0; axis < m_geometryAxes.size(); ++axis )
    {
      const auto& endpoints = m_geometryAxes[ axis ];
      bounds.m_minimum[ static_cast< int >( axis ) ] =
          static_cast< float >( *endpoints.begin() ) * cellSize;
      bounds.m_maximum[ static_cast< int >( axis ) ] =
          ( static_cast< float >( *endpoints.rbegin() ) + 1.0F ) * cellSize;
    }

    return bounds;
  }

  auto LevelRegistry::query( const Bounds& bounds ) const -> std::unordered_set< Entity* >
  {
    const auto first = cell( bounds.m_minimum );
    const auto last = cell( bounds.m_maximum );
    std::unordered_set< Entity* > result;
    const auto count =
        ( static_cast< double >( last[ 0 ] ) - static_cast< double >( first[ 0 ] ) + 1.0 ) *
        ( static_cast< double >( last[ 1 ] ) - static_cast< double >( first[ 1 ] ) + 1.0 ) *
        ( static_cast< double >( last[ 2 ] ) - static_cast< double >( first[ 2 ] ) + 1.0 );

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
          result.insert( entry->second.begin(), entry->second.end() );
      }
    }
    else
      for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
        for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
          for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
          {
            const auto entry = m_cells.find( Cell{ x, y, z } );
            if ( entry != m_cells.end() )
              result.insert( entry->second.begin(), entry->second.end() );
          }

    return result;
  }

  auto LevelRegistry::includeShadowCasters( std::unordered_set< Entity* >& candidates,
                                            const Bounds& view, const Bounds& world ) const -> void
  {
    // Collect casters separately so inserting them cannot invalidate iteration.
    std::unordered_set< Entity* > casters;
    for ( auto* entity : candidates )
    {
      if ( m_entries.at( entity ).m_type != LevelRegistryEntryType::Light )
        continue;

      const auto& light = static_cast< const Light& >( *entity );
      if ( !light.isVisible() || !light.considersLightBlocking() ||
           light.intensity() == 0.0F || light.type() == LightType::Ambient ||
           ( light.type() != LightType::Directional && light.radius() <= 0.0F ) ||
           ( light.type() == LightType::Spot && light.openingAngle() <= 0.0F ) )
        continue;

      Bounds bounds{};
      if ( light.type() == LightType::Directional )
      {
        // Extend the view opposite the light direction, only as far as the world.
        const auto direction = glm::vec3{ rotationMatrix( light.rotation() )[ 2 ] };
        const auto distance = glm::length( glm::max(
            glm::abs( world.m_minimum - view.m_maximum ),
            glm::abs( world.m_maximum - view.m_minimum ) ) );
        const auto displacement = -direction * distance;
        bounds.m_minimum = glm::max( world.m_minimum,
            view.m_minimum + glm::min( displacement, glm::vec3{ 0.0F } ) );
        bounds.m_maximum = glm::min( world.m_maximum,
            view.m_maximum + glm::max( displacement, glm::vec3{ 0.0F } ) );
      }
      else
      {
        const glm::vec3 extent{ light.radius() };
        bounds = Bounds{ .m_minimum = light.position() - extent,
                         .m_maximum = light.position() + extent };
      }

      if ( bounds.m_minimum.x > bounds.m_maximum.x ||
           bounds.m_minimum.y > bounds.m_maximum.y ||
           bounds.m_minimum.z > bounds.m_maximum.z )
        continue;

      for ( auto* caster : query( bounds ) )
        if ( caster->castsShadow() )
          casters.insert( caster );
    }

    candidates.merge( casters );
  }

  auto LevelRegistry::viewCandidates( const Camera* camera, float aspectRatio,
                                       float padding ) const -> std::unordered_set< Entity* >
  {
    const auto world = geometryBounds();
    auto view = camera && std::isfinite( aspectRatio ) && aspectRatio > 0.0F && world
                    ? viewBounds( *camera, aspectRatio, *world ) : std::nullopt;

    auto candidates = m_global;
    if ( !view )
    {
      // Without a usable camera region, retain the previous unculled behavior.
      for ( const auto& entry : m_entries )
        candidates.insert( entry.first );

      return candidates;
    }

    const auto size = ( view->m_maximum - view->m_minimum ) * padding;
    const glm::vec3 margin{ size.x, 0.0F, size.z };
    view->m_minimum -= margin;
    view->m_maximum += margin;
    candidates.merge( query( *view ) );
    includeShadowCasters( candidates, *view, *world );
    return candidates;
  }

  auto LevelRegistry::ordered( const std::unordered_set< Entity* >& candidates ) const
      -> std::vector< Entity* >
  {
    std::vector< Entity* > result( candidates.begin(), candidates.end() );
    std::ranges::sort( result, [this]( Entity* a, Entity* b ) -> bool
    {
      return m_entries.at( a ).m_order < m_entries.at( b ).m_order;
    } );
    return result;
  }

  auto LevelRegistry::updateCandidates( const Camera* camera, float aspectRatio ) const
      -> std::vector< Entity* >
  {
    // Near includes half the visible world width and depth on each side.
    auto candidates = viewCandidates( camera, aspectRatio, 0.5F );
    candidates.insert( m_always.begin(), m_always.end() );
    auto result = ordered( candidates );
    std::erase_if( result, []( const Entity* entity ) -> bool
    {
      return entity->updatePolicy() == UpdatePolicy::Never;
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
    return ordered( viewCandidates( camera, aspectRatio, 0.0F ) );
  }
}  // namespace engine::game
