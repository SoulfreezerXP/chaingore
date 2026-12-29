#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/vector_relational.hpp>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/collidable.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model_entity.h"
#include "scenery.h"
#include "segment_box.h"

namespace chaingore
{
  // Static wall in house-local axes. Each solid run supplies both the
  // collision box and all visible layers, including the lining and skirting.
  class DestructibleWall final : public engine::game::Entity,
                                 public engine::game::Collidable,
                                 public Destructible
  {
    static constexpr float cell = .20F;

  public:
    DestructibleWall( std::shared_ptr< BoxModels > boxModels,
                      glm::vec3 centerPoint, float yaw, glm::vec3 normal,
                      float width, float height, std::string_view outside,
                      std::string_view inside )
        : m_boxModels{ std::move( boxModels ) },
          m_fragmentMaterial{ m_boxModels->loadMaterial( outside ) },
          m_widthAxis{ normal.x == 0 ? 0 : 2 },
          m_width{ width },
          m_height{ height },
          m_columnCount{ static_cast< int >( std::ceil( width / cell ) ) },
          m_rowCount{ static_cast< int >( std::ceil( height / cell ) ) },
          m_columnWidth{ width / static_cast< float >( m_columnCount ) },
          m_yawCosine{ std::cos( yaw ) },
          m_yawSine{ std::sin( yaw ) },
          m_random{ static_cast< std::mt19937::result_type >( id() ) }
    {
      setPosition( centerPoint );
      setRotation( { 0, yaw, 0 } );
      setUpdatePolicy( engine::game::UpdatePolicy::Never );
      setCastsShadow( true );
      const auto axis = glm::abs( normal );
      const auto span = dimensionsOf( width, height );
      setDimensions( span + axis * .24F );
      m_collisionShapes.push_back(
          { .m_dimensions = dimensions(), .m_receivesDecals = true } );
      addLayer( outside, span + axis * .16F, normal * .04F, 2.24F );
      addLayer( inside, span + axis * .08F, normal * -.08F, 2.24F );
    }

    auto addLayer( std::string_view surface, glm::vec3 extent, glm::vec3 offset,
                   float repeat = 2.F ) -> void
    {
      m_layers.push_back( { .m_surface = std::string{ surface },
                            .m_size = extent,
                            .m_offset = offset,
                            .m_repeatMetres = repeat } );
      if ( m_windows.empty() && m_gaps.empty() )
        addPiece( m_layers.back(), extent, offset );
      else
        rebuild();
      setDimensions(
          glm::max( dimensions(), glm::abs( offset ) * 2.F + extent ) );
    }

    // Apertures are independent of the growing saw cuts. Width and height
    // are the clear span between jambs, relative to the wall's local axes.
    auto addWindow( engine::game::ModelEntity& frame, Breakable& pane ) -> void
    {
      const auto p = local( pane.position() );
      const auto half = pane.naturalDimensions() * .5F;
      // This wall recipe supports a single row of disjoint windows.
      if ( std::abs( p[ m_widthAxis ] ) + half.x > .5F * m_width ||
           std::abs( p.y ) + half.y > .5F * m_height )
        throw std::invalid_argument( "Window outside wall" );
      for ( const auto& other : m_windows )
        if ( p[ m_widthAxis ] - half.x < other.m_right &&
             p[ m_widthAxis ] + half.x > other.m_left )
          throw std::invalid_argument( "Overlapping window spans" );
      m_windows.push_back( { .m_left = p[ m_widthAxis ] - half.x,
                             .m_right = p[ m_widthAxis ] + half.x,
                             .m_bottom = p.y - half.y,
                             .m_top = p.y + half.y,
                             .m_frame = &frame,
                             .m_pane = &pane } );
      std::ranges::sort( m_windows, {}, &Window::m_left );
      rebuild();
    }

    auto addDetail( engine::game::ModelEntity& item ) -> void
    {
      m_details.push_back( &item );
    }

    [[nodiscard]] auto collisionShapes() const
        -> const std::vector< engine::game::CollisionShape >& override
    {
      return m_collisionShapes;
    }

    auto update( double ) -> void override
    {
    }

    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void override
    {
      const float alpha = opacity();
      for ( const auto& piece : m_pieces )
      {
        piece->setOpacity( alpha );
        piece->draw( renderer );
      }
    }

    [[nodiscard]] auto trace( glm::vec3 base, glm::vec3 tip,
                              float radius ) const
        -> std::optional< Contact > override
    {
      const auto origin = local( base ), end = local( tip );
      const auto halfSize = dimensions() * .5F + radius;
      if ( glm::any( glm::greaterThan( glm::min( origin, end ), halfSize ) ) ||
           glm::any( glm::lessThan( glm::max( origin, end ), -halfSize ) ) )
        return std::nullopt;
      const auto delta = end - origin;
      float nearest = 2;
      std::optional< Contact > result;
      for ( const auto& shape : collisionShapes() )
      {
        const auto half = shape.m_dimensions * .5F;
        const auto start = origin - shape.m_position;
        const auto enter = segmentBoxEntry( start, delta, half + radius );
        if ( !enter || *enter >= nearest )
          continue;
        nearest = *enter;
        // Keep boundary contacts inside the struck box, even at a cut edge.
        const auto inset = half - .001F;
        result = Contact{ .m_fraction = nearest,
                          .m_localPoint = shape.m_position +
                                          glm::clamp( start + delta * nearest,
                                                      -inset, inset ) };
      }
      return result;
    }

    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swingId, Debris& )
        -> void override
    {
      if ( swingId != m_swingId )
      {
        m_swingId = swingId;
        m_struck = false;
        m_centerCut = false;
      }
      const int x = static_cast< int >(
          ( hit.m_localPoint[ m_widthAxis ] + .5F * m_width ) / m_columnWidth );
      const int y =
          static_cast< int >( ( hit.m_localPoint.y + .5F * m_height ) / cell );
      fracture( x, y, local( attacker )[ m_widthAxis ] );
    }

    // The horizontal swing severs vertical strips. Let each crack propagate
    // outwards from its contact row up to the solid header.
    auto advanceBreaks( engine::game::Level&, Destruction& destruction,
                        float dt ) -> bool override
    {
      if ( !m_breaking )
        return false;
      m_breaking = false;
      bool changed = false;
      for ( auto& [ x, gap ] : m_gaps )
      {
        if ( gap.m_firstRow == 0 && gap.m_endRow == gap.m_targetEndRow )
          continue;
        if ( gap.m_delaySeconds <= 1.e-6F )
        {
          // A fresh hit opens a patch immediately. Geometry and collision
          // share its bounds, so subsequent cracks only eject intact cells.
          if ( gap.m_firstRow == gap.m_endRow && gap.m_burstRadius > 0 )
          {
            const int row = gap.m_firstRow;
            gap.m_firstRow = std::max( 0, row - gap.m_burstRadius );
            gap.m_endRow = std::min( gap.m_targetEndRow, row + gap.m_burstRadius + 1 );
            for ( int y = gap.m_firstRow; y < gap.m_endRow; ++y )
              eject( destruction, x, y, true );
          }
          else
          {
            if ( gap.m_firstRow != gap.m_endRow && gap.m_firstRow > 0 )
              eject( destruction, x, --gap.m_firstRow );
            if ( gap.m_endRow < gap.m_targetEndRow )
              eject( destruction, x, gap.m_endRow++ );
          }
          gap.m_delaySeconds += .020F;
          changed = true;
        }
        gap.m_delaySeconds -= dt;
        m_breaking |= gap.m_firstRow > 0 || gap.m_endRow < gap.m_targetEndRow;
      }
      if ( changed )
        rebuild();
      return m_breaking;
    }

  private:
    struct Gap
    {
      int m_firstRow, m_endRow;
      int m_targetEndRow;
      float m_delaySeconds;
      int m_burstRadius{};
    };

    struct Window
    {
      float m_left, m_right, m_bottom, m_top;
      engine::game::ModelEntity* m_frame;
      Breakable* m_pane;
    };
    std::vector< Window > m_windows;

    struct Layer
    {
      std::string m_surface;
      glm::vec3 m_size, m_offset;
      float m_repeatMetres;
    };
    std::shared_ptr< BoxModels > m_boxModels;
    std::shared_ptr< const engine::game::Material > m_fragmentMaterial;
    int m_widthAxis;
    float m_width, m_height;
    int m_columnCount, m_rowCount;
    float m_columnWidth, m_yawCosine, m_yawSine;
    std::mt19937 m_random;
    std::vector< Layer > m_layers;
    std::vector< engine::game::CollisionShape > m_collisionShapes;
    std::vector< std::unique_ptr< engine::game::ModelEntity > > m_pieces;
    std::vector< engine::game::ModelEntity* > m_details;
    std::map< int, Gap > m_gaps;
    std::uint64_t m_swingId{};
    bool m_struck{}, m_centerCut{}, m_breaking{};

    [[nodiscard]] auto local( glm::vec3 p ) const -> glm::vec3
    {
      p -= position();
      return { m_yawCosine * p.x - m_yawSine * p.z, p.y, m_yawSine * p.x + m_yawCosine * p.z };
    }

    [[nodiscard]] auto world( glm::vec3 p ) const -> glm::vec3
    {
      return position() + glm::vec3{ m_yawCosine * p.x + m_yawSine * p.z, p.y,
                                     -m_yawSine * p.x + m_yawCosine * p.z };
    }

    [[nodiscard]] auto dimensionsOf( float width, float height ) const
        -> glm::vec3
    {
      glm::vec3 v{ 0, height, 0 };
      v[ m_widthAxis ] = width;
      return v;
    }

    [[nodiscard]] auto center( int x, int y, int w, int h ) const -> glm::vec3
    {
      const float right = static_cast< float >( x + w ) * m_columnWidth;
      const float top =
          std::min( m_height, static_cast< float >( y + h ) * cell );
      return dimensionsOf(
          ( static_cast< float >( x ) * m_columnWidth + right - m_width ) * .5F,
          ( static_cast< float >( y ) * cell + top - m_height ) * .5F );
    }

    // Each column has a single expanding opening. A second hit can widen an
    // existing notch. A scheduled piece still blocks the chain until ejected.
    auto fracture( int x, int y, float playerX ) -> void
    {
      // Even at the edge, leave 1.80 m clear. A lower lip can catch the
      // player's shoulder above the reach of the horizontal swing.
      constexpr int clearanceRows = 9;
      // Open the contact point first. A glancing hit on a post must work
      // even when the player stands in an existing hole. If the guide then
      // crosses the player's path, carry the arc into the centre as well.
      const auto player = static_cast< int >(
          std::round( ( playerX + m_width * .5F ) / m_columnWidth ) );
      const bool atBreach =
          m_gaps.contains( player ) || m_gaps.contains( player - 1 );
      // Bias the opening towards the player to clear both shoulders. The saw
      // still opens its actual hit cell first, even on a glancing strike.
      const int reach = m_struck ? 3 : 2;
      const int middle = std::clamp( player, x - reach, x + 1 + reach );
      const bool crossing = !m_centerCut && middle == player;
      const auto found = m_gaps.find( x );
      if ( !crossing && found != m_gaps.end() && y < found->second.m_targetEndRow )
        return;

      if ( !m_struck || crossing )
      {
        m_centerCut = crossing || atBreach;
        std::uniform_int_distribution< int > roughness{ 0, 1 };
        for ( int col = std::max( 0, middle - 4 );
              col < std::min( m_columnCount, middle + 4 ); ++col )
        {
          const int edge = col < middle ? middle - 1 - col : col - middle;
          // Clear the entire sill. Only the top edge follows the ragged arch.
          const int arch = edge == 0 ? 2 : ( edge < 3 ? 1 : 0 );
          const int high = clearanceRows + arch + roughness( m_random );
          schedule( col, y, high, std::abs( col - x ) );
        }
        m_struck = true;
      }
      // Continue chipping solid material crossed later in this swing.
      schedule( x, y, std::max( clearanceRows, y + 2 ), 0 );
    }

    auto schedule( int x, int y, int high, int distance ) -> void
    {
      constexpr int radius = 3;
      const float delay =
          .012F * static_cast< float >( std::max( 0, distance - radius ) );
      high = std::min( m_rowCount, high );
      const int row = std::min( y, high - 1 );
      auto& gap = m_gaps
                      .try_emplace( x, Gap{ .m_firstRow = row,
                                            .m_endRow = row,
                                            .m_targetEndRow = row,
                                            .m_delaySeconds = delay } )
                      .first->second;
      if ( gap.m_firstRow == 0 && gap.m_endRow == gap.m_targetEndRow )
        gap.m_delaySeconds = delay;
      else if ( gap.m_firstRow == gap.m_endRow )
        gap.m_delaySeconds = std::min( gap.m_delaySeconds, delay );
      if ( gap.m_firstRow == gap.m_endRow )
        gap.m_burstRadius = std::max( gap.m_burstRadius, radius - distance );
      gap.m_targetEndRow = std::max( gap.m_targetEndRow, high );
      m_breaking = true;
    }

    auto eject( Destruction& destruction, int x, int y, bool burst = false )
        -> void
    {
      // Small, fast splinters reveal the cut instead of filling the opening.
      auto origin = center( x, y, 1, 1 );
      const float u = origin[ m_widthAxis ];
      for ( const auto& window : m_windows )
      {
        if ( u + m_columnWidth * .5F < window.m_left ||
             u - m_columnWidth * .5F > window.m_right ||
             origin.y + cell * .5F < window.m_bottom ||
             origin.y - cell * .5F > window.m_top )
          continue;
        // A cut through the support takes the frame and any unbroken
        // pane with it, including its collision shape.
        window.m_frame->setVisible( false );
        destruction.breakPane( *window.m_pane, world( origin ) );
        if ( u >= window.m_left && u <= window.m_right &&
             origin.y >= window.m_bottom && origin.y <= window.m_top )
          return;
      }
      std::uniform_real_distribution< float > spread{ -1, 1 };
      const bool small = burst || spread( m_random ) < -.36F;
      const auto angles = glm::vec3{ spread( m_random ), spread( m_random ),
                                     spread( m_random ) } *
                          2.F;
      const float outward = 3.5F + spread( m_random );
      auto velocityLocal = dimensionsOf( spread( m_random ) * 2.5F,
                                         2.6F + spread( m_random ) * 1.3F );
      velocityLocal[ 2 - m_widthAxis ] =
          std::copysign( outward, spread( m_random ) );
      if ( burst )
      {
        // Scatter the first fragments within their cells before the first draw.
        const float scatter = .25F * cell;
        origin[ m_widthAxis ] += scatter * spread( m_random );
        origin.y += scatter * spread( m_random );
        velocityLocal[ m_widthAxis ] *= 2.2F;
        velocityLocal.y = 1.8F + 3.8F * spread( m_random );
        velocityLocal[ 2 - m_widthAxis ] *= 1.8F;
      }
      auto& debris = destruction.debris();
      debris.launch( debris.wallFragment( small ), world( origin ),
                     world( velocityLocal ) - position(),
                     { spread( m_random ) * 16, spread( m_random ) * 18,
                       spread( m_random ) * 12 },
                     position().y - m_height * .5F, angles,
                     m_fragmentMaterial );
    }

    auto addPiece( const Layer& layer, glm::vec3 size, glm::vec3 offset,
                   engine::game::BoxUvRegion region = {} ) -> void
    {
      auto piece =
          std::make_unique< engine::game::ModelEntity >( m_boxModels->boxModel(
              layer.m_surface, size, layer.m_size / layer.m_repeatMetres, region ) );
      piece->setPosition( world( offset ) );
      piece->setRotation( rotation() );
      m_pieces.push_back( std::move( piece ) );
    }

    auto rebuild() -> void
    {
      m_collisionShapes.clear();
      // Keep unchanged shapes available for reuse until the new pieces exist.
      decltype( m_pieces ) previousPieces;
      previousPieces.swap( m_pieces );
      m_pieces.reserve( previousPieces.size() );
      const auto solid = [ & ]( float left, float right, float bottom,
                                float top ) -> void
      {
        if ( right - left <= .0001F || top - bottom <= .0001F )
          return;
        const auto offset =
            dimensionsOf( ( left + right ) * .5F, ( bottom + top ) * .5F );
        auto size = dimensionsOf( right - left, top - bottom );
        size[ 2 - m_widthAxis ] = .24F;
        m_collisionShapes.push_back( { .m_position = offset,
                                       .m_dimensions = size,
                                       .m_receivesDecals = true } );
        for ( const auto& layer : m_layers )
        {
          auto extent = layer.m_size;
          auto point = layer.m_offset;
          engine::game::BoxUvRegion region;
          for ( const int axis : { m_widthAxis, 1 } )
          {
            const float start = layer.m_offset[ axis ] - layer.m_size[ axis ] * .5F;
            const float end = layer.m_offset[ axis ] + layer.m_size[ axis ] * .5F;
            const float lo =
                std::max( offset[ axis ] - size[ axis ] * .5F, start );
            const float hi =
                std::min( offset[ axis ] + size[ axis ] * .5F, end );
            // The lining and trim each have their own original bounds.
            region.m_min[ axis ] =
                std::clamp( ( lo - start ) / layer.m_size[ axis ], 0.F, 1.F );
            region.m_max[ axis ] =
                std::clamp( ( hi - start ) / layer.m_size[ axis ], 0.F, 1.F );
            extent[ axis ] = hi - lo;
            point[ axis ] = ( lo + hi ) * .5F;
          }
          if ( extent[ m_widthAxis ] > .0001F && extent.y > .0001F )
            addPiece( layer, extent, point, region );
        }
      };
      // Split each surviving strip around the row of windows before
      // computing collision, decals and the original UVs of every layer.
      const auto add = [ & ]( int x, int y, int w, int h ) -> void
      {
        if ( w <= 0 || h <= 0 )
          return;
        float start = static_cast< float >( x ) * m_columnWidth - m_width * .5F;
        const float end =
            static_cast< float >( x + w ) * m_columnWidth - m_width * .5F;
        const float bottom = static_cast< float >( y ) * cell - m_height * .5F;
        const float top =
            std::min( m_height, static_cast< float >( y + h ) * cell ) -
            m_height * .5F;
        for ( const auto& window : m_windows )
        {
          if ( window.m_right <= start || window.m_left >= end ||
               window.m_top <= bottom || window.m_bottom >= top )
            continue;
          solid( start, window.m_left, bottom, top );
          const float first = std::max( start, window.m_left );
          start = std::min( end, window.m_right );
          solid( first, start, bottom, window.m_bottom );
          solid( first, start, window.m_top, top );
        }
        solid( start, end, bottom, top );
      };
      // One box per uninterrupted run. Identical gaps share both remaining
      // boxes.
      int left = 0;
      for ( auto it = m_gaps.begin(); it != m_gaps.end(); )
      {
        const auto [ x, gap ] = *it;
        add( left, 0, x - left, m_rowCount );
        left = x;
        do
        {
          ++left;
          ++it;
        } while ( it != m_gaps.end() && it->first == left &&
                  it->second.m_firstRow == gap.m_firstRow &&
                  it->second.m_endRow == gap.m_endRow );
        add( x, 0, left - x, gap.m_firstRow );
        add( x, gap.m_endRow, left - x, m_rowCount - gap.m_endRow );
      }
      add( left, 0, m_columnCount - left, m_rowCount );
      for ( const auto& part : m_details )
      {
        const auto p = local( part->position() );
        const float extent = part->naturalDimensions().x * .5F;
        for ( const auto& [ x, gap ] : m_gaps )
        {
          if ( gap.m_firstRow == gap.m_endRow )
            continue;
          const float dx = std::abs( p[ m_widthAxis ] -
                                     center( x, 0, 1, 1 )[ m_widthAxis ] );
          if ( dx <= extent + m_columnWidth * .5F &&
               p.y + m_height * .5F <=
                   static_cast< float >( gap.m_endRow ) * cell +
                       part->dimensions().y * .5F )
            part->setVisible( false );
        }
      }
      updateCollisionState();
    }
  };
}  // namespace chaingore
