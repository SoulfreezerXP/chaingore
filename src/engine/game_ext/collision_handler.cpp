#include "collision_handler.h"

#include <algorithm>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>
#include <limits>
#include <optional>
#include <queue>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "box_sweep.h"
#include "engine/game/collision_mesh.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game_ext
{
  namespace
  {
    constexpr unsigned maxCorrections = 8;

    struct Motion
    {
      CollisionBody& m_body;
      // Restart the path at the last corrected contact.
      glm::vec3 m_origin;
      float m_start{};
      std::vector< std::size_t > m_pairs{};
      unsigned m_corrections{};
      bool m_shifted{};
      // Height span of the solid shapes at tick start.
      float m_bottom{ std::numeric_limits< float >::infinity() };
      float m_top{ -std::numeric_limits< float >::infinity() };
    };

    [[nodiscard]] auto position( const Motion& motion, float fraction,
                                 glm::vec3 reference = {} ) -> glm::vec3
    {
      const auto t = fraction - motion.m_start;
      const auto& step = motion.m_body.m_step;
      return ( motion.m_origin - reference ) +
             t * ( step.m_linear + t * step.m_quadratic );
    }

    auto removeInward( glm::vec3& value, glm::vec3 normal ) -> void
    {
      value -= std::min( glm::dot( value, normal ), 0.F ) * normal;
    }

    // Stop at the actual impact time. Only the rest of this tick loses the
    // inward component of acceleration. A force pulling away still applies.
    auto stop( Motion& motion, float fraction, glm::vec3 normal ) -> bool
    {
      auto& step = motion.m_body.m_step;
      auto tangent = step.m_linear +
                     2.F * ( fraction - motion.m_start ) * step.m_quadratic;
      const float approach = glm::dot( tangent, normal );
      if ( approach > 1.e-6F ||
           ( approach >= -1.e-6F &&
             glm::dot( step.m_quadratic, normal ) >= -1.e-6F ) )
        return false;
      motion.m_origin = position( motion, fraction );
      motion.m_start = fraction;
      removeInward( tangent, normal );
      step.m_linear = tangent;
      removeInward( step.m_quadratic, normal );

      auto& velocity = motion.m_body.m_next.m_physics.m_velocity;
      auto& delta = step.m_deltaVelocity;
      auto impactVelocity = velocity - ( 1.F - fraction ) * delta;
      removeInward( impactVelocity, normal );
      removeInward( delta, normal );
      velocity = impactVelocity + ( 1.F - fraction ) * delta;
      // Bound repeated corrections in tight corners per mover.
      if ( ++motion.m_corrections >= maxCorrections )
        step.m_linear = step.m_quadratic = glm::vec3{ 0.F };
      motion.m_body.m_next.m_transform.m_position = position( motion, 1.F );
      return fraction < 1.F;
    }

    struct Shape
    {
      Motion& m_motion;
      CollisionShapeId m_id;
      BoxPath m_path;
      int m_steps;
      glm::vec3 m_min;
      glm::vec3 m_max;
    };

    [[nodiscard]] auto key( const Shape& shape )
    {
      return std::pair{ shape.m_motion.m_body.m_entity.id(), shape.m_id };
    }

    [[nodiscard]] auto box( const Shape& shape, float time,
                            glm::vec3 reference ) -> game::OrientedBox
    {
      return boxAt( shape.m_path, time,
                    position( shape.m_motion, time, reference ) );
    }

    auto extent( const game::OrientedBox& box ) -> glm::vec3
    {
      return glm::abs( box.m_axes[ 0 ] ) * box.m_halfExtent.x +
             glm::abs( box.m_axes[ 1 ] ) * box.m_halfExtent.y +
             glm::abs( box.m_axes[ 2 ] ) * box.m_halfExtent.z;
    }

    auto makeShape( Motion& motion, CollisionShapeId id ) -> Shape
    {
      const auto& from = motion.m_body.m_start;
      const auto& to = motion.m_body.m_next;
      const auto& before = from.m_geometry.m_collisionMesh;
      const auto& after = to.m_geometry.m_collisionMesh;
      const auto& end = after[ id ];
      // A replacement mesh has no path from unrelated old boxes.
      const bool same = before.size() == after.size() &&
                        before[ id ].m_templateIndex == end.m_templateIndex;
      const BoxPath path{ .m_from = from.m_transform,
                          .m_to = to.m_transform,
                          .m_start = same ? before[ id ] : end,
                          .m_end = end };
      const int count = steps( path );
      const auto a = boxAt( path, 0.F, motion.m_origin );
      auto low = a.m_center - extent( a );
      auto high = a.m_center + extent( a );
      if ( hasCollisionShapeAttribute( end, CollisionShapeAttribute::Solid ) )
      {
        motion.m_bottom = std::min( motion.m_bottom, low.y );
        motion.m_top = std::max( motion.m_top, high.y );
      }
      // The centre translation is covered by the travel margin below.
      if ( path.m_from.m_rotation != path.m_to.m_rotation ||
           path.m_from.m_scale != path.m_to.m_scale ||
           path.m_start.m_dimensions != path.m_end.m_dimensions ||
           path.m_start.m_position != path.m_end.m_position ||
           path.m_start.m_rotation != path.m_end.m_rotation )
        for ( int i = 1; i <= count; ++i )
        {
          const auto box = boxAt(
              path, static_cast< float >( i ) / static_cast< float >( count ),
              motion.m_origin );
          low = glm::min( low, box.m_center - extent( box ) );
          high = glm::max( high, box.m_center + extent( box ) );
        }
      // A slide can change direction, but never increases the travel budget.
      const auto& step = motion.m_body.m_step;
      const float margin = glm::length( step.m_linear ) +
                           glm::length( step.m_quadratic ) + 1.e-5F;
      return { .m_motion = motion,
               .m_id = id,
               .m_path = path,
               .m_steps = count,
               .m_min = low - margin,
               .m_max = high + margin };
    }

    // A raised foot can clear a ledge even while the body approaches its
    // side. Classify the approach once for the whole body. Falling from
    // above or jumping from below still uses the actual surface normal.
    auto blocksClimbing( const Shape& obstacle, const Motion& mover ) -> bool
    {
      if ( hasCollisionShapeAttribute( obstacle.m_path.m_end,
                                       CollisionShapeAttribute::Walkable ) )
        return false;
      const auto start =
          boxAt( obstacle.m_path, 0.F, obstacle.m_path.m_from.m_position );
      const auto halfHeight = extent( start ).y;
      return mover.m_bottom < start.m_center.y + halfHeight - 1.e-5F &&
             mover.m_top > start.m_center.y - halfHeight + 1.e-5F;
    }

    struct Pair
    {
      const Shape& m_a;
      const Shape& m_b;
      bool m_blocking;
      bool m_horizontal;
      bool m_reported{};
      unsigned m_revision{};
    };

    [[nodiscard]] auto firstHit( const Pair& pair, float start )
        -> std::optional< BoxHit >
    {
      const int steps = std::max( pair.m_a.m_steps, pair.m_b.m_steps );
      // Resolve in a common local frame to preserve small movements even
      // when the pair is far from the world origin.
      const auto reference = pair.m_a.m_motion.m_origin;
      auto a = box( pair.m_a, start, reference );
      auto b = box( pair.m_b, start, reference );
      for ( int i = 1; i <= steps; ++i )
      {
        const float end =
            static_cast< float >( i ) / static_cast< float >( steps );
        if ( end <= start )
          continue;
        const auto nextA = box( pair.m_a, end, reference );
        const auto nextB = box( pair.m_b, end, reference );
        const auto duration = end - start;
        const auto scale = duration * duration;
        if ( auto hit =
                 sweep( a, nextA, b, nextB,
                        pair.m_a.m_motion.m_body.m_step.m_quadratic * scale,
                        pair.m_b.m_motion.m_body.m_step.m_quadratic * scale ) )
        {
          hit->m_point += reference;
          hit->m_fraction = start + hit->m_fraction * ( end - start );
          return hit;
        }
        a = nextA;
        b = nextB;
        start = end;
      }
      return std::nullopt;
    }

    auto report( Pair& pair, const BoxHit& hit ) -> void
    {
      if ( pair.m_reported )
        return;
      pair.m_reported = true;
      const auto deliver = [ &hit, &pair ]( const Shape& source,
                                            const Shape& target,
                                            glm::vec3 normal ) -> void
      {
        if ( !hasCollisionShapeAttribute(
                 target.m_path.m_end,
                 CollisionShapeAttribute::ReceiveContacts ) )
          return;
        target.m_motion.m_body.m_messages.push_back(
            { .m_sourceId = source.m_motion.m_body.m_entity.id(),
              .m_targetId = target.m_motion.m_body.m_entity.id(),
              .m_sourceCollisionShapeId = source.m_id,
              .m_targetCollisionShapeId = target.m_id,
              .m_fraction = hit.m_fraction,
              .m_point = hit.m_point,
              .m_normal = normal,
              .m_blocking = pair.m_blocking } );
      };
      deliver( pair.m_b, pair.m_a, hit.m_normal );
      deliver( pair.m_a, pair.m_b, -hit.m_normal );
    }

    // Keep an existing pair's notification flag when the search grows.
    auto knownPair( const Shape& a, const Shape& b,
                    const std::vector< Pair >& pairs ) -> bool
    {
      const auto& left = a.m_motion.m_pairs;
      const auto& right = b.m_motion.m_pairs;
      const auto& indices = left.size() < right.size() ? left : right;
      for ( const auto index : indices )
        if ( &pairs[ index ].m_a == &a && &pairs[ index ].m_b == &b )
          return true;
      return false;
    }

    // The sorted lower bounds visit each unordered shape pair at most once.
    auto addCandidates( const std::vector< Shape >& shapes,
                        std::vector< Pair >& pairs ) -> void
    {
      if ( shapes.empty() )
        return;
      const bool expanding = !pairs.empty();
      // Sweep along the widest spread. A fixed axis degenerates for rows
      // of objects sharing one coordinate.
      std::vector< const Shape* > sorted;
      sorted.reserve( shapes.size() );
      auto low = shapes.front().m_min;
      auto high = low;
      for ( const auto& shape : shapes )
      {
        sorted.push_back( &shape );
        low = glm::min( low, shape.m_min );
        high = glm::max( high, shape.m_min );
      }
      const auto spread = high - low;
      int axis = spread.x >= spread.z ? 0 : 2;
      if ( spread.y > spread[ axis ] )
        axis = 1;
      std::ranges::sort( sorted, {},
                         [ axis ]( const Shape* shape ) -> float
                         {
                           return shape->m_min[ axis ];
                         } );
      for ( std::size_t i = 0; i < sorted.size(); ++i )
        for ( std::size_t j = i + 1; j < sorted.size(); ++j )
        {
          auto* a = sorted[ i ];
          auto* b = sorted[ j ];
          if ( b->m_min[ axis ] > a->m_max[ axis ] )
            break;
          if ( &a->m_motion == &b->m_motion ||
               glm::any( glm::greaterThan( a->m_min, b->m_max ) ) ||
               glm::any( glm::greaterThan( b->m_min, a->m_max ) ) )
            continue;
          if ( key( *b ) < key( *a ) )
            std::swap( a, b );
          if ( expanding &&
               ( ( !a->m_motion.m_shifted && !b->m_motion.m_shifted ) ||
                 knownPair( *a, *b, pairs ) ) )
            continue;
          a->m_motion.m_pairs.push_back( pairs.size() );
          b->m_motion.m_pairs.push_back( pairs.size() );
          constexpr auto solid = CollisionShapeAttribute::Solid;
          pairs.push_back(
              { .m_a = *a,
                .m_b = *b,
                .m_blocking =
                    hasCollisionShapeAttribute( a->m_path.m_end, solid ) &&
                    hasCollisionShapeAttribute( b->m_path.m_end, solid ),
                .m_horizontal = blocksClimbing( *a, b->m_motion ) ||
                                blocksClimbing( *b, a->m_motion ) } );
        }
    }

    // Stopping the centre at impact does not stop local motion, rotation or
    // scaling. Separate the final boxes without adding speed to either body.
    auto separate( Pair& pair ) -> bool
    {
      auto& a = pair.m_a.m_motion;
      auto& b = pair.m_b.m_motion;
      const float massA = a.m_body.m_next.m_physics.m_mass;
      const float massB = b.m_body.m_next.m_physics.m_mass;
      if ( massA == 0.F && massB == 0.F )
        return false;
      if ( !pair.m_blocking && pair.m_reported )
        return false;

      auto& posA = a.m_body.m_next.m_transform.m_position;
      auto& posB = b.m_body.m_next.m_transform.m_position;
      const auto contact = overlap( boxAt( pair.m_a.m_path, 1.F, {} ),
                                    boxAt( pair.m_b.m_path, 1.F, posB - posA ),
                                    pair.m_horizontal );
      if ( !contact )
        return false;
      report( pair, { .m_fraction = 1.F,
                      .m_point = posA + contact->m_point,
                      .m_normal = contact->m_normal,
                      .m_approaching = false } );
      if ( !pair.m_blocking )
        return false;

      // Zero mass means scripted motion. Otherwise share the correction
      // in proportion to inverse mass.
      const float shareA = massA == 0.F   ? 0.F
                           : massB == 0.F ? 1.F
                                          : massB / ( massA + massB );
      const auto correction = contact->m_depth * contact->m_separationAxis;
      if ( massA > 0.F )
      {
        posA += shareA * correction;
        removeInward( a.m_body.m_next.m_physics.m_velocity,
                      contact->m_separationAxis );
        a.m_shifted = true;
      }
      if ( massB > 0.F )
      {
        posB -= ( 1.F - shareA ) * correction;
        removeInward( b.m_body.m_next.m_physics.m_velocity,
                      -contact->m_separationAxis );
        b.m_shifted = true;
      }
      return true;
    }

    auto resolveOverlaps( std::vector< Shape >& shapes,
                          std::vector< Pair >& pairs ) -> void
    {
      for ( unsigned pass = 0; pass < maxCorrections; ++pass )
      {
        bool changed = false;
        for ( auto& pair : pairs )
          if ( pass == 0 || pair.m_a.m_motion.m_shifted ||
               pair.m_b.m_motion.m_shifted )
            changed |= separate( pair );
        if ( !changed || pass + 1 == maxCorrections )
          return;

        // A shift moves every box on the body, including boxes which did
        // not touch the original obstacle.
        bool expanded = false;
        for ( auto& shape : shapes )
        {
          if ( !shape.m_motion.m_shifted )
            continue;
          const auto end =
              boxAt( shape.m_path, 1.F, shape.m_path.m_to.m_position );
          const auto half = extent( end );
          const auto low = glm::min( shape.m_min, end.m_center - half );
          const auto high = glm::max( shape.m_max, end.m_center + half );
          expanded |= low != shape.m_min || high != shape.m_max;
          shape.m_min = low;
          shape.m_max = high;
        }
        if ( expanded )
          addCandidates( shapes, pairs );
      }
    }

    struct Prediction
    {
      Pair* m_pair;
      unsigned m_revision;
      BoxHit m_hit;
    };

    [[nodiscard]] auto key( const Prediction& event )
    {
      return std::tuple{ event.m_hit.m_fraction, key( event.m_pair->m_a ),
                         key( event.m_pair->m_b ) };
    }

    auto operator<( const Prediction& event, const Prediction& other ) -> bool
    {
      return key( event ) > key( other );
    }
  }  // namespace

  auto CollisionHandler::resolve( std::span< CollisionBody > bodies ) -> void
  {
    if ( bodies.size() < 2 )
      return;

    std::vector< Motion > motions;
    motions.reserve( bodies.size() );
    std::size_t shapeCount{};
    for ( const auto& body : bodies )
      shapeCount += body.m_next.m_geometry.m_collisionMesh.size();
    std::vector< Shape > shapes;
    shapes.reserve( shapeCount );
    for ( auto& body : bodies )
    {
      const auto origin = body.m_start.m_transform.m_position;
      auto& motion = motions.emplace_back( body, origin );
      for ( CollisionShapeId i = 0;
            i < body.m_next.m_geometry.m_collisionMesh.size(); ++i )
        shapes.push_back( makeShape( motion, i ) );
    }
    std::vector< Pair > pairs;
    addCandidates( shapes, pairs );
    std::priority_queue< Prediction > queue;
    const auto predict = [ &queue ]( Pair& pair, float start ) -> void
    {
      ++pair.m_revision;
      if ( const auto hit = firstHit( pair, start ) )
        queue.push(
            { .m_pair = &pair, .m_revision = pair.m_revision, .m_hit = *hit } );
    };
    for ( auto& pair : pairs ) predict( pair, 0.F );

    while ( !queue.empty() )
    {
      const auto event = queue.top();
      queue.pop();
      auto& pair = *event.m_pair;
      if ( event.m_revision != pair.m_revision )
        continue;

      const auto& hit = event.m_hit;
      report( pair, hit );
      if ( !hit.m_approaching || !pair.m_blocking )
        continue;

      // A stop can invalidate a predicted contact, or create one on the new
      // path. Revisit only pairs involving the corrected bodies.
      auto& a = pair.m_a.m_motion;
      auto& b = pair.m_b.m_motion;
      auto normal = hit.m_normal;
      if ( pair.m_horizontal )
      {
        normal.y = 0.F;
        const auto length = glm::length( normal );
        if ( length < 1.e-6F )
          continue;
        normal /= length;
      }
      const bool changedA = stop( a, hit.m_fraction, normal );
      const bool changedB = stop( b, hit.m_fraction, -normal );
      if ( changedA )
        for ( const auto i : a.m_pairs ) predict( pairs[ i ], hit.m_fraction );
      if ( changedB )
        for ( const auto i : b.m_pairs )
          if ( !changedA || ( &pairs[ i ].m_a.m_motion != &a &&
                              &pairs[ i ].m_b.m_motion != &a ) )
            predict( pairs[ i ], hit.m_fraction );
    }
    resolveOverlaps( shapes, pairs );
  }
}  // namespace engine::game_ext
