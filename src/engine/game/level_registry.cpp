#include "level_registry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "engine/game/camera.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/light.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_state.h"

namespace engine::game
{
  namespace
  {
    constexpr float cellSize = 4.F;

    auto visitCells( const auto& range, auto visit ) -> void
    {
      const auto& low = range.m_minimum;
      const auto& high = range.m_maximum;
      for ( int x = low[ 0 ]; x <= high[ 0 ]; ++x )
        for ( int y = low[ 1 ]; y <= high[ 1 ]; ++y )
          for ( int z = low[ 2 ]; z <= high[ 2 ]; ++z )
            visit( std::array{ x, y, z } );
    }

    auto inView( const std::array< int, 3 >& key,
                 std::span< const glm::vec4 > planes ) -> bool
    {
      const auto centre =
          ( glm::vec3{ key[ 0 ], key[ 1 ], key[ 2 ] } + .5F ) * cellSize;
      for ( const auto& plane : planes )
        if ( glm::dot( plane, glm::vec4{ centre, 1.F } ) < 0.F )
          return false;
      return true;
    }
  }  // namespace

  auto LevelRegistry::cell( glm::vec3 point ) -> Cell
  {
    const auto coordinate = []( float value ) -> int
    {
      const auto index = std::floor( static_cast< double >( value ) /
                                     static_cast< double >( cellSize ) );
      if ( !std::isfinite( index ) ||
           index < std::numeric_limits< int >::min() ||
           index >= std::numeric_limits< int >::max() )
        throw std::invalid_argument( "Position outside level registry range" );
      return static_cast< int >( index );
    };
    return { coordinate( point.x ), coordinate( point.y ),
             coordinate( point.z ) };
  }

  auto LevelRegistry::cells( const Entity& entity, const EntityState& state )
      -> std::optional< Range >
  {
    if ( dynamic_cast< const Camera* >( &entity ) )
      return {};
    const auto& transform = state.m_transform;
    const auto position = worldCenter( transform );
    if ( const auto* light = dynamic_cast< const Light* >( &entity ) )
    {
      const auto& settings = light->m_settings;
      if ( settings.m_type == LightType::Ambient ||
           settings.m_type == LightType::Directional )
        return {};
      return Range{ .m_minimum = cell( position - settings.m_radius ),
                    .m_maximum = cell( position + settings.m_radius ) };
    }

    const auto region = bounds( entity, state );
    return Range{ .m_minimum = cell( region.m_minimum ),
                  .m_maximum = cell( region.m_maximum ) };
  }

  auto LevelRegistry::bounds( const OrientedBox& box ) -> Region
  {
    const auto half = glm::abs( box.m_axes[ 0 ] ) * box.m_halfExtent.x +
                      glm::abs( box.m_axes[ 1 ] ) * box.m_halfExtent.y +
                      glm::abs( box.m_axes[ 2 ] ) * box.m_halfExtent.z;
    return { .m_minimum = box.m_center - half,
             .m_maximum = box.m_center + half };
  }

  auto LevelRegistry::bounds( const Entity& entity, const EntityState& state )
      -> Region
  {
    const auto& transform = state.m_transform;
    const auto position = worldCenter( transform );
    const auto rotation = glm::mat3_cast( transform.m_rotation );
    const auto extent = [ & ]( glm::vec3 dimensions ) -> glm::vec3
    {
      const auto half = glm::abs( transform.m_scale * dimensions ) * .5F;
      return glm::abs( rotation[ 0 ] ) * half.x +
             glm::abs( rotation[ 1 ] ) * half.y +
             glm::abs( rotation[ 2 ] ) * half.z;
    };
    const auto half = extent( state.m_geometry.m_dimensions );
    auto minimum = position - half;
    auto maximum = position + half;
    if ( const auto* modelEntity =
             dynamic_cast< const ModelEntity* >( &entity ) )
    {
      const auto& model = *modelEntity->m_model;
      const auto centre = position + rotation * ( transform.m_scale *
                                                  model.maxDimensionsOffset() );
      const auto modelHalf = extent( model.maxDimensions() );
      minimum = glm::min( minimum, centre - modelHalf );
      maximum = glm::max( maximum, centre + modelHalf );
    }
    // A procedural shape or a carried tool may extend beyond the model.
    for ( const auto& shape : state.m_geometry.m_collisionMesh )
    {
      const auto box =
          bounds( worldOrientedBox( renderState( state ), shape ) );
      minimum = glm::min( minimum, box.m_minimum );
      maximum = glm::max( maximum, box.m_maximum );
    }
    return { .m_minimum = minimum, .m_maximum = maximum };
  }

  auto LevelRegistry::update( std::size_t index, const Entity& entity,
                              const EntityState& state ) -> void
  {
    const auto range = cells( entity, state );
    if ( index == m_entries.size() )
    {
      m_entries.push_back(
          { .m_cells = {},
            .m_light = dynamic_cast< const Light* >( &entity ) } );
      m_candidateStamps.push_back( 0 );
    }
    auto& entry = m_entries.at( index );
    entry.m_castsShadow = state.m_appearance.m_castsShadow;
    entry.m_updates = state.m_updatePolicy != UpdatePolicy::Never;
    if ( entry.m_light )
      entry.m_lightDirection =
          state.m_transform.m_rotation * glm::vec3{ 0, 0, 1 };
    if ( state.m_updatePolicy == UpdatePolicy::Always )
      m_always.insert( index );
    else
      m_always.erase( index );
    if ( !range )
    {
      m_global.insert( index );
      return;
    }
    if ( entry.m_cells == range )
      return;
    if ( entry.m_cells )
      visitCells( *entry.m_cells,
                  [ & ]( const Cell& key ) -> void
                  {
                    auto& members = m_cells.at( key );
                    std::erase( members, index );
                    if ( members.empty() )
                      m_cells.erase( key );
                    if ( !entry.m_light && --m_heights.at( key[ 1 ] ) == 0 )
                      m_heights.erase( key[ 1 ] );
                  } );
    entry.m_cells = range;
    visitCells( *range,
                [ & ]( const Cell& key ) -> void
                {
                  auto& members = m_cells[ key ];
                  // Light radii extend beyond the floor. They do not lower the
                  // ground.
                  if ( !entry.m_light )
                    ++m_heights[ key[ 1 ] ];
                  members.push_back( index );
                } );
  }

  // Clip the frustum to the occupied height of the level. This keeps the far
  // plane of a downward-looking camera from selecting the entire landscape.
  auto LevelRegistry::viewRegion( const glm::mat4& viewProjection ) const
      -> std::optional< Region >
  {
    const auto inverse = glm::inverse( viewProjection );
    const float bottom =
        static_cast< float >( m_heights.begin()->first ) * cellSize;
    const float top =
        static_cast< float >( m_heights.rbegin()->first + 1 ) * cellSize;
    Region view{
        .m_minimum = glm::vec3{ std::numeric_limits< float >::max() },
        .m_maximum = glm::vec3{ std::numeric_limits< float >::lowest() } };
    const auto include = [ & ]( glm::vec3 point ) -> void
    {
      view.m_minimum = glm::min( view.m_minimum, point );
      view.m_maximum = glm::max( view.m_maximum, point );
    };
    std::array< glm::vec3, 8 > corners{};
    for ( std::size_t i = 0; i < corners.size(); ++i )
    {
      const auto point =
          inverse * glm::vec4{ ( i & 1U ) ? 1.F : -1.F, ( i & 2U ) ? 1.F : -1.F,
                               ( i & 4U ) ? 1.F : -1.F, 1.F };
      corners[ i ] = glm::vec3{ point } / point.w;
      const auto a = corners[ i ];
      if ( a.y >= bottom && a.y <= top )
        include( a );
      for ( const auto bit : std::array< std::size_t, 3 >{ 1, 2, 4 } )
      {
        if ( !( i & bit ) )
          continue;
        const auto b = corners[ i ^ bit ];
        for ( const auto height : { bottom, top } )
          if ( ( a.y < height && b.y > height ) ||
               ( a.y > height && b.y < height ) )
            include( a + ( b - a ) * ( ( height - a.y ) / ( b.y - a.y ) ) );
      }
    }
    // The camera is the common origin of perspective rays. In clip space
    // this point has x = y = w = 0. An orthographic view has no such origin.
    const auto eye = inverse[ 2 ];
    if ( eye.w != 0.F )
    {
      const auto centre = glm::vec3{ eye } / eye.w;
      view.m_minimum =
          glm::max( view.m_minimum, centre - Camera::visibilityDistance );
      view.m_maximum =
          glm::min( view.m_maximum, centre + Camera::visibilityDistance );
    }
    if ( view.m_minimum.x > view.m_maximum.x ||
         view.m_minimum.y > view.m_maximum.y ||
         view.m_minimum.z > view.m_maximum.z )
      return {};
    return view;
  }

  auto LevelRegistry::collect( const Region& region, const auto& include,
                               std::span< const glm::vec4 > planes,
                               bool collectByRow ) const -> void
  {
    const Range range{ .m_minimum = cell( region.m_minimum ),
                       .m_maximum = cell( region.m_maximum ) };
    const auto& low = range.m_minimum;
    const auto& high = range.m_maximum;
    double volume = 1.;
    for ( std::size_t i = 0; i < 3; ++i )
      volume *= static_cast< double >( high[ i ] ) - low[ i ] + 1.;

    // Wide queries are cheaper as a linear pass over registration ranges.
    // Test the same cell centres as the sparse lookup, including at the edges.
    constexpr double comparisonsPerLookup = 8.;
    if ( volume * comparisonsPerLookup >
         static_cast< double >( m_entries.size() ) )
    {
      const auto intersects = [ & ]( const Range& cells ) -> bool
      {
        Range overlap;
        for ( std::size_t i = 0; i < 3; ++i )
        {
          if ( cells.m_maximum[ i ] < low[ i ] ||
               cells.m_minimum[ i ] > high[ i ] )
            return false;
          overlap.m_minimum[ i ] = std::max( cells.m_minimum[ i ], low[ i ] );
          overlap.m_maximum[ i ] = std::min( cells.m_maximum[ i ], high[ i ] );
        }
        if ( planes.empty() )
          return true;
        const auto& first = overlap.m_minimum;
        const auto& last = overlap.m_maximum;
        for ( int x = first[ 0 ]; x <= last[ 0 ]; ++x )
          for ( int y = first[ 1 ]; y <= last[ 1 ]; ++y )
            for ( int z = first[ 2 ]; z <= last[ 2 ]; ++z )
              if ( inView( { x, y, z }, planes ) )
                return true;
        return false;
      };
      for ( std::size_t index = 0; index < m_entries.size(); ++index )
      {
        const auto& cells = m_entries[ index ].m_cells;
        if ( cells && intersects( *cells ) )
          include( index );
      }
      return;
    }

    const auto append = [ & ]( const Cell& key,
                               const Candidates& members ) -> void
    {
      if ( inView( key, planes ) )
        std::ranges::for_each( members, include );
    };
    // Cells are ordered by X, Y, Z. For views and shadows, seek once
    // per row and visit only occupied cells in its Z interval.
    if ( collectByRow )
    {
      for ( int x = low[ 0 ]; x <= high[ 0 ]; ++x )
        for ( int y = low[ 1 ]; y <= high[ 1 ]; ++y )
        {
          const Cell last{ x, y, high[ 2 ] };
          for ( auto it = m_cells.lower_bound( Cell{ x, y, low[ 2 ] } );
                it != m_cells.end() && it->first <= last; ++it )
            append( it->first, it->second );
        }
      return;
    }
    if ( volume > static_cast< double >( m_cells.size() ) )
    {
      for ( auto it = m_cells.lower_bound( low );
            it != m_cells.end() && it->first <= high; ++it )
      {
        const auto& key = it->first;
        if ( key[ 1 ] >= low[ 1 ] && key[ 1 ] <= high[ 1 ] &&
             key[ 2 ] >= low[ 2 ] && key[ 2 ] <= high[ 2 ] )
          append( key, it->second );
      }
      return;
    }
    visitCells( range,
                [ & ]( const Cell& key ) -> void
                {
                  if ( const auto found = m_cells.find( key );
                       found != m_cells.end() )
                    append( key, found->second );
                } );
  }

  auto LevelRegistry::query( glm::vec3 minimum, glm::vec3 maximum ) const
      -> Candidates
  {
    Candidates result;
    collect(
        { .m_minimum = minimum, .m_maximum = maximum },
        [ & ]( std::size_t index ) -> void
        {
          result.push_back( index );
        },
        {}, /*collectByRow=*/false );
    if ( !std::ranges::is_sorted( result ) )
      std::ranges::sort( result );
    result.erase( std::ranges::unique( result ).begin(), result.end() );
    return result;
  }

  auto LevelRegistry::candidates(
      const std::optional< glm::mat4 >& viewProjection, Query query ) const
      -> Candidates
  {
    const bool forUpdate = query == Query::Update;
    const auto eligible = [ & ]( std::size_t index ) -> bool
    {
      const auto& entry = m_entries[ index ];
      if ( forUpdate )
        return entry.m_updates;
      return query != Query::Models || !entry.m_light;
    };
    if ( !viewProjection || m_heights.empty() )
    {
      Candidates all;
      for ( std::size_t i = 0; i < m_entries.size(); ++i )
        if ( eligible( i ) )
          all.push_back( i );
      return all;
    }

    // Zero marks unused slots. Clear old stamps only on counter wraparound.
    if ( ++m_candidateGeneration == 0 )
    {
      std::ranges::fill( m_candidateStamps, 0 );
      m_candidateGeneration = 1;
    }
    Candidates result;
    const auto select = [ & ]( std::size_t index ) -> bool
    {
      if ( m_candidateStamps[ index ] == m_candidateGeneration )
        return false;
      m_candidateStamps[ index ] = m_candidateGeneration;
      result.push_back( index );
      return true;
    };

    // Only lights in the original view extend the search.
    Candidates lights;
    const auto include = [ & ]( std::size_t index ) -> void
    {
      if ( !eligible( index ) || !select( index ) )
        return;
      const auto* light = m_entries[ index ].m_light;
      if ( query == Query::Scene && light &&
           light->m_settings.m_considersLightBlocking )
        lights.push_back( index );
    };
    std::ranges::for_each( m_global, include );
    const auto view = viewRegion( *viewProjection );
    if ( forUpdate )
      std::ranges::for_each( m_always, include );
    if ( view )
    {
      // The visible screen runs from -w to +w. Add half a screen per side
      // for updates, even when the camera points towards the horizon.
      const auto rows = glm::transpose( *viewProjection );
      const auto limit = rows[ 3 ] * ( forUpdate ? 2.F : 1.F );
      std::array planes{ limit + rows[ 0 ], limit - rows[ 0 ],
                         limit + rows[ 1 ], limit - rows[ 1 ] };
      // Expand each plane by the projected half extent of a 4 m cell.
      for ( auto& plane : planes )
      {
        const auto normal = glm::abs( glm::vec3{ plane } );
        plane.w += .5F * cellSize * ( normal.x + normal.y + normal.z );
      }
      const auto padding = forUpdate
                               ? .5F * ( view->m_maximum - view->m_minimum ) *
                                     glm::vec3{ 1, 0, 1 }
                               : glm::vec3{};
      collect( { .m_minimum = view->m_minimum - padding,
                 .m_maximum = view->m_maximum + padding },
               include, planes );
    }
    if ( query == Query::Scene && view )
    {
      const auto includeShadow = [ & ]( std::size_t index ) -> void
      {
        if ( m_entries[ index ].m_castsShadow )
          select( index );
      };
      for ( const auto light : lights )
      {
        const auto& entry = m_entries[ light ];
        if ( entry.m_cells )
        {
          const auto& bounds = *entry.m_cells;
          const auto corner = []( const Cell& key ) -> glm::vec3
          {
            return glm::vec3{ key[ 0 ], key[ 1 ], key[ 2 ] } * cellSize;
          };
          collect( { .m_minimum = corner( bounds.m_minimum ),
                     .m_maximum = corner( bounds.m_maximum ) + cellSize },
                   includeShadow );
        }
        else if ( entry.m_light->m_settings.m_type == LightType::Directional )
        {
          // A caster can sit outside the camera, towards the light.
          const auto direction = entry.m_lightDirection;
          if ( std::abs( direction.y ) < 1.e-6F )
          {
            for ( std::size_t index = 0; index < m_entries.size(); ++index )
              includeShadow( index );
            continue;
          }
          const auto height =
              ( static_cast< float >( m_heights.rbegin()->first ) -
                static_cast< float >( m_heights.begin()->first ) + 1.F ) *
              cellSize;
          const auto displacement =
              -direction * ( height / std::abs( direction.y ) );
          collect( { .m_minimum = view->m_minimum +
                                  glm::min( displacement, glm::vec3{} ),
                     .m_maximum = view->m_maximum +
                                  glm::max( displacement, glm::vec3{} ) },
                   includeShadow );
        }
      }
    }
    if ( !std::ranges::is_sorted( result ) )
      std::ranges::sort( result );
    return result;
  }

  auto LevelRegistry::updateCandidates(
      const std::optional< glm::mat4 >& viewProjection ) const -> Candidates
  {
    return candidates( viewProjection, Query::Update );
  }

  auto LevelRegistry::drawCandidates(
      const std::optional< glm::mat4 >& viewProjection, bool modelsOnly ) const
      -> Candidates
  {
    return candidates( viewProjection,
                       modelsOnly ? Query::Models : Query::Scene );
  }
}  // namespace engine::game
