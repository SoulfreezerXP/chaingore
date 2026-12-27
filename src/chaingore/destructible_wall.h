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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "chaingore/destructible.h"
#include "engine/game/collidable.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "engine/game/sound_manager_interface.h"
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
    static constexpr std::string_view breakSound{ "wall-break" };
    static constexpr std::string_view contactSound{ "chainsaw-contact-wall" };
    class Chip final : public engine::game::ModelEntity
    {
    public:
      Chip( std::shared_ptr< const engine::game::Model > model, float floor )
          : ModelEntity{ std::move( model ) }, m_floor{ floor }
      {
      }

      auto update( double deltaTime ) -> void override
      {
        const auto dt = static_cast< float >( deltaTime );
        m_age += dt;
        auto speed = velocity();
        speed.y -= 9.81F * dt;
        auto next = position() + speed * dt;
        const float restHeight = m_floor + naturalDimensions().y * .5F;
        if ( next.y <= restHeight )
        {
          next.y = restHeight;
          speed = {};
          setAngularVelocity( {} );
          setRotation( { 0, rotation().y, 0 } );
        }
        setVelocity( speed );
        setPosition( next );
        setRotation( rotation() + angularVelocity() * dt );
        if ( m_age > 1.2F )
          setOpacity( std::max( 0.0F, 1.0F - ( m_age - 1.2F ) * 3.0F ) );
        if ( opacity() == 0 )
        {
          setVisible( false );
          setUpdatePolicy( engine::game::UpdatePolicy::Never );
        }
      }

    private:
      float m_floor;
      float m_age{};
    };

  public:
    static auto preload( engine::game::SoundManagerInterface& soundManager )
        -> void
    {
      soundManager.preload( contactSound );
      soundManager.preload( breakSound );
    }

    DestructibleWall( std::shared_ptr< BoxModels > boxModels,
                      glm::vec3 centerPoint, float yaw, glm::vec3 normal,
                      float width, float height, std::string_view outside,
                      std::string_view inside )
        : m_boxModels{ std::move( boxModels ) },
          m_surface{ outside },
          m_axis{ normal.x == 0 ? 0 : 2 },
          m_width{ width },
          m_height{ height },
          m_columns{ static_cast< int >( std::ceil( width / cell ) ) },
          m_rows{ static_cast< int >( std::ceil( height / cell ) ) },
          m_step{ width / static_cast< float >( m_columns ) },
          m_c{ std::cos( yaw ) },
          m_s{ std::sin( yaw ) },
          m_random{ static_cast< std::mt19937::result_type >( id() ) }
    {
      setPosition( centerPoint );
      setRotation( { 0, yaw, 0 } );
      setUpdatePolicy( engine::game::UpdatePolicy::Never );
      setCastsShadow( true );
      const auto axis = glm::abs( normal );
      const auto span = dimensionsOf( width, height );
      setDimensions( span + axis * .24F );
      m_shapes.push_back( { .m_dimensions = dimensions() } );
      addLayer( outside, span + axis * .16F, normal * .04F, 2.24F );
      addLayer( inside, span + axis * .08F, normal * -.08F, 2.24F );
    }

    auto addLayer( std::string_view surface, glm::vec3 extent, glm::vec3 offset,
                   float repeat = 2.F ) -> void
    {
      m_layers.push_back( { .surface = std::string{ surface },
                            .size = extent,
                            .offset = offset,
                            .repeat = repeat } );
      addPiece( m_layers.back(), extent, offset );
      setDimensions(
          glm::max( dimensions(), glm::abs( offset ) * 2.F + extent ) );
    }

    auto addDetail( engine::game::ModelEntity& item ) -> void
    {
      m_details.push_back( &item );
    }

    [[nodiscard]] auto collisionShapes() const
        -> const std::vector< engine::game::CollisionShape >& override
    {
      return m_shapes;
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
        result = Contact{ .fraction = nearest,
                          .localPoint = shape.m_position +
                                        glm::clamp( start + delta * nearest,
                                                    -inset, inset ) };
      }
      return result;
    }

    auto cut( Contact hit, glm::vec3 attacker, std::uint64_t swing,
              engine::game::SoundManagerInterface& soundManager )
        -> void override
    {
      if ( swing != m_swing )
      {
        m_swing = swing;
        m_struck = false;
        m_centreCut = false;
      }
      const bool previous = m_struck;
      const int x = static_cast< int >(
          ( hit.localPoint[ m_axis ] + .5F * m_width ) / m_step );
      const int y =
          static_cast< int >( ( hit.localPoint.y + .5F * m_height ) / cell );
      fracture( x, y, local( attacker )[ m_axis ] );
      if ( !previous && m_struck )
        soundManager.play( contactSound );
    }

    // The horizontal swing severs vertical strips. Let each crack propagate
    // outwards from its contact row up to the solid header.
    auto advanceBreaks( engine::game::Level& level,
                        engine::game::SoundManagerInterface& soundManager,
                        float dt ) -> void override
    {
      if ( !m_breaking )
        return;
      m_breaking = false;
      bool changed = false;
      for ( auto& [ x, gap ] : m_gaps )
      {
        if ( gap.low == 0 && gap.high == gap.top )
          continue;
        if ( gap.delay <= 1.e-6F )
        {
          // A fresh hit opens a patch immediately. Geometry and collision
          // share its bounds, so subsequent cracks only eject intact cells.
          if ( gap.low == gap.high && gap.burstRadius > 0 )
          {
            const int row = gap.low;
            gap.low = std::max( 0, row - gap.burstRadius );
            gap.high = std::min( gap.top, row + gap.burstRadius + 1 );
            for ( int y = gap.low; y < gap.high; ++y )
              eject( level, x, y, true );
          }
          else
          {
            if ( gap.low != gap.high && gap.low > 0 )
              eject( level, x, --gap.low );
            if ( gap.high < gap.top )
              eject( level, x, gap.high++ );
          }
          gap.delay += .030F;
          changed = true;
        }
        gap.delay -= dt;
        m_breaking |= gap.low > 0 || gap.high < gap.top;
      }
      if ( changed )
      {
        if ( std::exchange( m_breakSoundPending, false ) )
          soundManager.play( breakSound );
        rebuild();
      }
    }

  private:
    struct Gap
    {
      int low, high;
      int top;
      float delay;
      int burstRadius{};
    };

    struct Layer
    {
      std::string surface;
      glm::vec3 size, offset;
      float repeat;
    };
    std::shared_ptr< BoxModels > m_boxModels;
    std::string m_surface;
    int m_axis;
    float m_width, m_height;
    int m_columns, m_rows;
    float m_step, m_c, m_s;
    std::mt19937 m_random;
    std::vector< Layer > m_layers;
    std::vector< engine::game::CollisionShape > m_shapes;
    std::vector< std::unique_ptr< engine::game::ModelEntity > > m_pieces;
    std::vector< engine::game::ModelEntity* > m_details;
    std::map< int, Gap > m_gaps;
    std::uint64_t m_swing{};
    bool m_struck{}, m_centreCut{}, m_breaking{}, m_breakSoundPending{};

    [[nodiscard]] auto local( glm::vec3 p ) const -> glm::vec3
    {
      p -= position();
      return { m_c * p.x - m_s * p.z, p.y, m_s * p.x + m_c * p.z };
    }

    [[nodiscard]] auto world( glm::vec3 p ) const -> glm::vec3
    {
      return position() +
             glm::vec3{ m_c * p.x + m_s * p.z, p.y, -m_s * p.x + m_c * p.z };
    }

    [[nodiscard]] auto dimensionsOf( float width, float height ) const
        -> glm::vec3
    {
      glm::vec3 v{ 0, height, 0 };
      v[ m_axis ] = width;
      return v;
    }

    [[nodiscard]] auto center( int x, int y, int w, int h ) const -> glm::vec3
    {
      const float right = static_cast< float >( x + w ) * m_step;
      const float top =
          std::min( m_height, static_cast< float >( y + h ) * cell );
      return dimensionsOf(
          ( static_cast< float >( x ) * m_step + right - m_width ) * .5F,
          ( static_cast< float >( y ) * cell + top - m_height ) * .5F );
    }

    // Each column has a single expanding opening. A second hit can widen an
    // existing notch. A scheduled piece still blocks the chain until ejected.
    auto fracture( int x, int y, float playerX ) -> void
    {
      // Open the contact point first. A glancing hit on a post must work
      // even when the player stands in an existing hole. If the guide then
      // crosses the player's path, carry the arc into the centre as well.
      const auto player = static_cast< int >(
          std::round( ( playerX + m_width * .5F ) / m_step ) );
      const bool atBreach =
          m_gaps.contains( player ) || m_gaps.contains( player - 1 );
      const int middle = !m_struck ? std::clamp( player, x, x + 1 )
                                   : std::clamp( player, x - 3, x + 4 );
      const bool crossing = !m_centreCut && middle == player;
      const auto found = m_gaps.find( x );
      if ( !crossing && found != m_gaps.end() && y < found->second.top )
        return;

      if ( !m_struck || crossing )
      {
        m_centreCut = crossing || atBreach;
        std::uniform_int_distribution< int > roughness{ 0, 1 };
        for ( int col = std::max( 0, middle - 4 );
              col < std::min( m_columns, middle + 4 ); ++col )
        {
          const int edge = col < middle ? middle - 1 - col : col - middle;
          // Clear the entire sill. Only the top edge follows the ragged arch.
          const int high = ( edge < 2    ? 10
                             : edge == 2 ? 9
                                         : 8 ) +
                           roughness( m_random );
          schedule( col, y, high, std::abs( col - x ) );
        }
        if ( !m_struck )
          m_breakSoundPending = true;
        m_struck = true;
      }
      // Continue chipping solid material crossed later in this swing.
      schedule( x, y, std::max( 9, y + 2 ), 0 );
    }

    auto schedule( int x, int y, int high, int distance ) -> void
    {
      constexpr int radius = 2;
      const float delay =
          .012F * static_cast< float >( std::max( 0, distance - radius ) );
      high = std::min( m_rows, high );
      const int row = std::min( y, high - 1 );
      auto& gap =
          m_gaps
              .try_emplace(
                  x,
                  Gap{ .low = row, .high = row, .top = row, .delay = delay } )
              .first->second;
      if ( gap.low == 0 && gap.high == gap.top )
        gap.delay = delay;
      else if ( gap.low == gap.high )
        gap.delay = std::min( gap.delay, delay );
      if ( gap.low == gap.high )
        gap.burstRadius = std::max( gap.burstRadius, radius - distance );
      gap.top = std::max( gap.top, high );
      m_breaking = true;
    }

    auto eject( engine::game::Level& level, int x, int y, bool burst = false )
        -> void
    {
      // Small, fast splinters reveal the cut instead of filling the opening.
      const float size = burst ? cell * .46F : cell;
      auto chip = std::make_unique< Chip >(
          m_boxModels->boxModel( m_surface, glm::vec3{ size }, 2.24F ),
          position().y - m_height * .5F );
      auto origin = center( x, y, 1, 1 );
      std::uniform_real_distribution< float > spread{ -1, 1 };
      const float outward = 3.5F + spread( m_random );
      auto velocityLocal = dimensionsOf( spread( m_random ) * 2.5F,
                                         2.6F + spread( m_random ) * 1.3F );
      velocityLocal[ 2 - m_axis ] =
          std::copysign( outward, spread( m_random ) );
      if ( burst )
      {
        // Scatter the first fragments within their cells before the first draw.
        const float scatter = .5F * ( cell - size );
        origin[ m_axis ] += scatter * spread( m_random );
        origin.y += scatter * spread( m_random );
        chip->setRotation( { spread( m_random ), spread( m_random ),
                             spread( m_random ) } );
        velocityLocal[ m_axis ] *= 2.2F;
        velocityLocal.y = 1.8F + 3.8F * spread( m_random );
        velocityLocal[ 2 - m_axis ] *= 1.8F;
      }
      chip->setPosition( world( origin ) );
      chip->setVelocity( world( velocityLocal ) - position() );
      chip->setAngularVelocity( { spread( m_random ) * 16,
                                  spread( m_random ) * 18,
                                  spread( m_random ) * 12 } );
      chip->setUpdatePolicy( engine::game::UpdatePolicy::Always );
      level.add( std::move( chip ) );
    }

    auto addPiece( const Layer& layer, glm::vec3 size, glm::vec3 offset,
                   engine::game::BoxUvRegion region = {} ) -> void
    {
      auto piece =
          std::make_unique< engine::game::ModelEntity >( m_boxModels->boxModel(
              layer.surface, size, layer.size / layer.repeat, region ) );
      piece->setPosition( world( offset ) );
      piece->setRotation( rotation() );
      m_pieces.push_back( std::move( piece ) );
    }

    auto rebuild() -> void
    {
      m_shapes.clear();
      // Keep unchanged shapes available for reuse until the new pieces exist.
      decltype( m_pieces ) previousPieces;
      previousPieces.swap( m_pieces );
      m_pieces.reserve( previousPieces.size() );
      const auto add = [ & ]( int x, int y, int w, int h ) -> void
      {
        if ( w == 0 || h == 0 )
          return;
        const auto offset = center( x, y, w, h );
        auto size = dimensionsOf(
            static_cast< float >( w ) * m_step,
            std::min( m_height, static_cast< float >( y + h ) * cell ) -
                static_cast< float >( y ) * cell );
        size[ 2 - m_axis ] = .24F;
        m_shapes.push_back( { .m_position = offset, .m_dimensions = size } );
        for ( const auto& layer : m_layers )
        {
          auto extent = layer.size;
          auto point = layer.offset;
          engine::game::BoxUvRegion region;
          for ( const int axis : { m_axis, 1 } )
          {
            const float start = layer.offset[ axis ] - layer.size[ axis ] * .5F;
            const float end = layer.offset[ axis ] + layer.size[ axis ] * .5F;
            const float lo =
                std::max( offset[ axis ] - size[ axis ] * .5F, start );
            const float hi =
                std::min( offset[ axis ] + size[ axis ] * .5F, end );
            // The lining and trim each have their own original bounds.
            region.m_min[ axis ] =
                std::clamp( ( lo - start ) / layer.size[ axis ], 0.F, 1.F );
            region.m_max[ axis ] =
                std::clamp( ( hi - start ) / layer.size[ axis ], 0.F, 1.F );
            extent[ axis ] = hi - lo;
            point[ axis ] = ( lo + hi ) * .5F;
          }
          if ( extent[ m_axis ] > .0001F && extent.y > .0001F )
            addPiece( layer, extent, point, region );
        }
      };
      // One box per uninterrupted run. Identical gaps share both remaining
      // boxes.
      int left = 0;
      for ( auto it = m_gaps.begin(); it != m_gaps.end(); )
      {
        const auto [ x, gap ] = *it;
        add( left, 0, x - left, m_rows );
        left = x;
        do
        {
          ++left;
          ++it;
        } while ( it != m_gaps.end() && it->first == left &&
                  it->second.low == gap.low && it->second.high == gap.high );
        add( x, 0, left - x, gap.low );
        add( x, gap.high, left - x, m_rows - gap.high );
      }
      add( left, 0, m_columns - left, m_rows );
      for ( const auto& part : m_details )
      {
        const auto p = local( part->position() );
        const float extent = part->naturalDimensions().x * .5F;
        for ( const auto& [ x, gap ] : m_gaps )
        {
          if ( gap.low == gap.high )
            continue;
          const float dx =
              std::abs( p[ m_axis ] - center( x, 0, 1, 1 )[ m_axis ] );
          if ( dx <= extent + m_step * .5F &&
               p.y + m_height * .5F <= static_cast< float >( gap.high ) * cell +
                                           part->dimensions().y * .5F )
            part->setVisible( false );
        }
      }
      updateCollisionState();
    }
  };
}  // namespace chaingore
