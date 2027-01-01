#include "collision_handler.h"

#include <algorithm>
#include <cstddef>
#include <deque>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "box_sweep.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"
#include "level_registry.h"

namespace engine::game
{
  namespace
  {
    constexpr unsigned maxCorrections = 8;

    // Bodies outside the simulation region still obstruct a crossing.
    auto collisionMass( const CollisionBody& body ) -> float
    {
      return body.m_simulated ? body.m_newState.m_physics.m_mass : 0.F;
    }

    struct Motion
    {
      CollisionBody& m_body;
      // Restart the path at the last corrected contact.
      glm::vec3 m_origin;
      std::size_t m_index;
      std::size_t m_firstShape;
      bool m_moving;
      std::size_t m_shapeCount{};
      std::optional< LevelRegistry::Region > m_searched{};
      float m_start{};
      std::vector< std::size_t > m_pairs{};
      unsigned m_corrections{};
      bool m_shifted{};
      // Displacement per unit tick imposed by moving surfaces. This ends
      // with the pose interval and never becomes persistent velocity.
      glm::vec3 m_push{};
      float m_pushEnd{ 1.F };
      unsigned m_pushes{};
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
             t * ( step.m_linear + motion.m_push + t * step.m_quadratic );
    }

    auto restart( Motion& motion, float fraction ) -> void
    {
      auto& step = motion.m_body.m_step;
      motion.m_origin = position( motion, fraction );
      step.m_linear += 2.F * ( fraction - motion.m_start ) * step.m_quadratic;
      motion.m_start = fraction;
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
      const auto tangent = step.m_linear + 2.F * ( fraction - motion.m_start ) *
                                               step.m_quadratic;
      const float approach = glm::dot( tangent, normal );
      if ( approach > 1.e-6F ||
           ( approach >= -1.e-6F &&
             glm::dot( step.m_quadratic, normal ) >= -1.e-6F ) )
        return false;
      restart( motion, fraction );
      removeInward( step.m_linear, normal );
      removeInward( step.m_quadratic, normal );

      motion.m_body.m_newState.m_dirty = true;
      auto& velocity = motion.m_body.m_newState.m_physics.m_velocity;
      auto& delta = step.m_deltaVelocity;
      auto impactVelocity = velocity - ( 1.F - fraction ) * delta;
      removeInward( impactVelocity, normal );
      removeInward( delta, normal );
      velocity = impactVelocity + ( 1.F - fraction ) * delta;
      // Bound repeated corrections in tight corners per mover.
      if ( ++motion.m_corrections >= maxCorrections )
        step.m_linear = step.m_quadratic = glm::vec3{ 0.F };
      motion.m_body.m_newState.m_transform.m_position = position( motion, 1.F );
      return fraction < 1.F;
    }

    struct Shape
    {
      Motion& m_motion;
      CollisionBody& m_owner;
      CollisionShapeId m_id;
      BoxPath m_path;
      int m_steps;
      glm::vec3 m_min;
      glm::vec3 m_max;
    };

    [[nodiscard]] auto key( const Shape& shape )
    {
      return std::pair{ shape.m_owner.m_entity.id(), shape.m_id };
    }

    [[nodiscard]] auto box( const Shape& shape, float time,
                            glm::vec3 reference ) -> OrientedBox
    {
      return boxAt( shape.m_path, time,
                    position( shape.m_motion, time, reference ) );
    }

    auto extent( const OrientedBox& box ) -> glm::vec3
    {
      return glm::abs( box.m_axes[ 0 ] ) * box.m_halfExtent.x +
             glm::abs( box.m_axes[ 1 ] ) * box.m_halfExtent.y +
             glm::abs( box.m_axes[ 2 ] ) * box.m_halfExtent.z;
    }

    auto makeShape( Motion& motion, CollisionBody& owner, CollisionShapeId id )
        -> Shape
    {
      const auto& before = owner.m_oldState.m_geometry.m_collisionMesh;
      const auto& after = owner.m_newState.m_geometry.m_collisionMesh;
      const auto& end = after[ id ];
      // Never interpolate between unrelated shapes after mesh replacement.
      const bool same = before.size() == after.size() &&
                        before[ id ].m_templateIndex == end.m_templateIndex;
      const BoxPath path{ .m_from = motion.m_body.m_oldState.m_transform,
                          .m_to = motion.m_body.m_newState.m_transform,
                          .m_start = same ? before[ id ] : end,
                          .m_end = end,
                          .m_path = owner.m_path };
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
      if ( !path.m_path.empty() || path.m_from.m_pivot != path.m_to.m_pivot ||
           path.m_from.m_rotation != path.m_to.m_rotation ||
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
      // Allow sliding in any direction. A push can expand this bound later.
      const auto& step = motion.m_body.m_step;
      const float margin = glm::length( step.m_linear ) +
                           glm::length( step.m_quadratic ) + 1.e-5F;
      return { .m_motion = motion,
               .m_owner = owner,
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
      // A fixed surface cannot climb the other body. Its own walkability
      // still applies when the pair is checked in the opposite direction.
      if ( collisionMass( mover.m_body ) == 0.F &&
           mover.m_body.m_step.m_linear == glm::vec3{} )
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
      const float until =
          std::min( pair.m_a.m_motion.m_pushEnd, pair.m_b.m_motion.m_pushEnd );
      // Resolve in a common local frame to preserve small movements even
      // when the pair is far from the world origin.
      const auto reference = pair.m_a.m_motion.m_origin;
      auto a = box( pair.m_a, start, reference );
      auto b = box( pair.m_b, start, reference );
      for ( int i = 1; i <= steps && start < until; ++i )
      {
        const float end = std::min(
            until, static_cast< float >( i ) / static_cast< float >( steps ) );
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
          hit->m_endFraction = end;
          hit->m_fraction = std::min( end, start + hit->m_fraction * duration );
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
        target.m_owner.m_messages.push_back(
            { .m_sourceId = source.m_owner.m_entity.id(),
              .m_targetId = target.m_owner.m_entity.id(),
              .m_contextId = source.m_path.m_end.m_contextId,
              .m_sourceAttributes = source.m_path.m_end.m_attributes,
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

    auto intersects( glm::vec3 low, glm::vec3 high, const Shape& b ) -> bool
    {
      return !glm::any( glm::greaterThan( low, b.m_max ) ) &&
             !glm::any( glm::greaterThan( b.m_min, high ) );
    }

    auto addPair( const Shape* a, const Shape* b, std::deque< Pair >& pairs )
        -> void
    {
      if ( key( *b ) < key( *a ) )
        std::swap( a, b );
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

    // The sorted lower bounds visit each unordered shape pair at most once.
    auto addCandidates( const std::deque< Shape >& shapes,
                        std::deque< Pair >& pairs ) -> void
    {
      if ( shapes.empty() )
        return;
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
          if ( ( a->m_motion.m_moving || b->m_motion.m_moving ) &&
               &a->m_motion != &b->m_motion &&
               intersects( a->m_min, a->m_max, *b ) )
            addPair( a, b, pairs );
        }
    }

    // The registry contains the old poses. All moving shapes also enter the
    // same sweep so two paths can meet far from either starting cell.
    class BroadPhase
    {
      std::set< std::size_t >& m_movers;
      const LevelRegistry& m_registry;
      const CollisionHandler::BodyLookup& m_bodyAt;
      std::map< std::size_t, Motion > m_motions{};
      std::deque< Shape > m_shapes{};
      std::deque< Pair > m_pairs{};

      auto include( std::size_t index ) -> Motion&
      {
        auto& member = m_bodyAt( index );
        index = member.m_root.value_or( index );
        if ( const auto found = m_motions.find( index );
             found != m_motions.end() )
          return found->second;
        auto& body = member.m_root ? m_bodyAt( index ) : member;
        Motion candidate{ .m_body = body,
                          .m_origin = body.m_oldState.m_transform.m_position,
                          .m_index = index,
                          .m_firstShape = m_shapes.size(),
                          .m_moving = m_movers.contains( index ) };
        auto& motion =
            m_motions.emplace( index, std::move( candidate ) ).first->second;
        // Temporary union of references. A shape shares its root's physical
        // motion but reports its own entity and original mesh index.
        const auto append = [ & ]( CollisionBody& owner ) -> void
        {
          const auto count = owner.m_newState.m_geometry.m_collisionMesh.size();
          for ( CollisionShapeId id = 0; id < count; ++id )
            m_shapes.push_back( makeShape( motion, owner, id ) );
          motion.m_shapeCount += count;
        };
        append( body );
        for ( auto* part : body.m_parts ) append( *part );
        return motion;
      }

      auto query( Motion& motion, glm::vec3 low, glm::vec3 high ) -> void
      {
        if ( motion.m_searched )
        {
          low = glm::min( low, motion.m_searched->m_minimum );
          high = glm::max( high, motion.m_searched->m_maximum );
          if ( low == motion.m_searched->m_minimum &&
               high == motion.m_searched->m_maximum )
            return;
        }
        motion.m_searched =
            LevelRegistry::Region{ .m_minimum = low, .m_maximum = high };
        for ( const auto index : m_registry.query( low, high ) )
          include( index );
      }

    public:
      BroadPhase( std::set< std::size_t >& movers,
                  const LevelRegistry& registry,
                  const CollisionHandler::BodyLookup& bodyAt )
          : m_movers{ movers }, m_registry{ registry }, m_bodyAt{ bodyAt }
      {
      }

      auto pairs() -> std::deque< Pair >&
      {
        return m_pairs;
      }

      auto motions() -> std::map< std::size_t, Motion >&
      {
        return m_motions;
      }

      auto collect() -> void
      {
        for ( const auto index : m_movers )
        {
          auto& motion = include( index );
          if ( motion.m_index != index )
            continue;
          const auto& body = motion.m_body;
          const auto count = motion.m_shapeCount;
          if ( count == 0 )
            continue;
          const auto start =
              LevelRegistry::bounds( body.m_entity, body.m_oldState );
          const auto end =
              LevelRegistry::bounds( body.m_entity, body.m_newState );
          auto low = glm::min( start.m_minimum, end.m_minimum );
          auto high = glm::max( start.m_maximum, end.m_maximum );
          // Include intermediate poses, curved travel and possible slides.
          for ( std::size_t i = 0; i < count; ++i )
          {
            const auto& shape = m_shapes[ motion.m_firstShape + i ];
            low = glm::min( low, shape.m_min );
            high = glm::max( high, shape.m_max );
          }
          query( motion, low, high );
        }
        addCandidates( m_shapes, m_pairs );
      }

      // A displaced neighbour becomes a mover in this same tick. Its old
      // bounds have only been paired with movers, never with resting shapes.
      auto expand( Motion& motion, glm::vec3 extra ) -> void
      {
        const bool wasMoving = motion.m_moving;
        if ( !wasMoving )
        {
          m_movers.insert( motion.m_index );
          motion.m_moving = true;
        }
        const auto count = motion.m_shapeCount;
        for ( std::size_t i = 0; i < count; ++i )
        {
          auto& shape = m_shapes[ motion.m_firstShape + i ];
          auto low = shape.m_min + glm::min( extra, glm::vec3{} );
          auto high = shape.m_max + glm::max( extra, glm::vec3{} );
          if ( motion.m_shifted )
          {
            const auto end =
                boxAt( shape.m_path, 1.F, shape.m_path.m_to.m_position );
            low = glm::min( low, end.m_center - extent( end ) );
            high = glm::max( high, end.m_center + extent( end ) );
          }
          if ( wasMoving && low == shape.m_min && high == shape.m_max )
            continue;
          query( motion, low, high );
          for ( const auto& other : m_shapes )
          {
            if ( &other.m_motion == &motion || !intersects( low, high, other ) )
              continue;
            if ( ( wasMoving || other.m_motion.m_moving ) &&
                 intersects( shape.m_min, shape.m_max, other ) )
              continue;
            addPair( &shape, &other, m_pairs );
          }
          shape.m_min = low;
          shape.m_max = high;
        }
      }
    };

    auto poseMoves( const Shape& shape ) -> bool
    {
      const auto& path = shape.m_path;
      return !path.m_path.empty() || path.m_from.m_pivot != path.m_to.m_pivot ||
             path.m_start.m_position != path.m_end.m_position ||
             path.m_start.m_rotation != path.m_end.m_rotation ||
             ( path.m_end.m_rotateWithEntity &&
               path.m_from.m_rotation != path.m_to.m_rotation );
    }

    // Zero mass means scripted motion. Otherwise share the correction
    // in proportion to inverse mass.
    auto share( float massA, float massB ) -> float
    {
      return massA == 0.F   ? 0.F
             : massB == 0.F ? 1.F
                            : massB / ( massA + massB );
    }

    // Follow the contacting side even if the shape would cross the entire
    // other box. The gap is in metres, time in fractions of the full tick.
    auto surfacePush( const Pair& pair, const BoxHit& hit ) -> glm::vec3
    {
      const auto t = hit.m_fraction;
      const auto end = hit.m_endFraction;
      const auto reference = pair.m_a.m_motion.m_origin;
      const auto gap = [ & ]( float time, glm::vec3 normal ) -> float
      {
        return surfaceGap( box( pair.m_a, time, reference ),
                           box( pair.m_b, time, reference ), normal );
      };
      // Leave existing penetration for separate(). A rotating face must
      // be measured on its new axis, not at the reach of its farthest tip.
      const float advance =
          std::min( 0.F, gap( t, hit.m_normal ) ) - gap( end, hit.m_endNormal );
      if ( advance <= 1.e-6F || end <= t )
        return {};
      auto normal = hit.m_endNormal;
      if ( pair.m_horizontal )
        normal.y = 0.F;
      return normal * ( advance / ( end - t ) );
    }

    auto push( Motion& motion, const BoxHit& hit, glm::vec3 change,
               BroadPhase& broadPhase ) -> bool
    {
      if ( collisionMass( motion.m_body ) == 0.F )
        return false;
      motion.m_pushEnd = hit.m_endFraction;
      if ( change == glm::vec3{} || motion.m_pushes >= maxCorrections )
        return false;
      restart( motion, hit.m_fraction );
      ++motion.m_pushes;
      motion.m_push += change;
      motion.m_body.m_newState.m_dirty = true;
      motion.m_body.m_newState.m_transform.m_position = position( motion, 1.F );
      // The new path can reach bodies outside the original candidate set.
      broadPhase.expand( motion,
                         change * ( hit.m_endFraction - hit.m_fraction ) );
      return true;
    }

    // Residual overlap has no swept path. Only these contacts use tick end.
    auto separate( Pair& pair ) -> bool
    {
      auto& a = pair.m_a.m_motion;
      auto& b = pair.m_b.m_motion;
      const float massA = collisionMass( a.m_body );
      const float massB = collisionMass( b.m_body );
      if ( massA == 0.F && massB == 0.F )
        return false;
      if ( !pair.m_blocking && pair.m_reported )
        return false;

      auto& posA = a.m_body.m_newState.m_transform.m_position;
      auto& posB = b.m_body.m_newState.m_transform.m_position;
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

      const float shareA = share( massA, massB );
      const auto correction = contact->m_depth * contact->m_separationAxis;
      if ( massA > 0.F )
      {
        a.m_body.m_newState.m_dirty = true;
        posA += shareA * correction;
        removeInward( a.m_body.m_newState.m_physics.m_velocity,
                      contact->m_separationAxis );
        a.m_shifted = true;
      }
      if ( massB > 0.F )
      {
        b.m_body.m_newState.m_dirty = true;
        posB -= ( 1.F - shareA ) * correction;
        removeInward( b.m_body.m_newState.m_physics.m_velocity,
                      -contact->m_separationAxis );
        b.m_shifted = true;
      }
      return true;
    }

    auto resolveOverlaps( BroadPhase& broadPhase ) -> void
    {
      for ( unsigned pass = 0; pass < maxCorrections; ++pass )
      {
        bool changed = false;
        for ( auto& pair : broadPhase.pairs() )
          if ( pass == 0 || pair.m_a.m_motion.m_shifted ||
               pair.m_b.m_motion.m_shifted )
            changed |= separate( pair );
        if ( !changed )
          return;
        for ( auto& [ index, motion ] : broadPhase.motions() )
          if ( motion.m_shifted )
            broadPhase.expand( motion, {} );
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

  auto CollisionHandler::resolve( std::set< std::size_t >& movers,
                                  const LevelRegistry& registry,
                                  const BodyLookup& bodyAt ) -> void
  {
    BroadPhase broadPhase{ movers, registry, bodyAt };
    broadPhase.collect();
    auto& pairs = broadPhase.pairs();
    std::priority_queue< Prediction > queue;
    const auto predict = [ &queue ]( Pair& pair, float start ) -> void
    {
      ++pair.m_revision;
      // A reported sensor pair can neither emit again nor change the path.
      if ( pair.m_reported && !pair.m_blocking )
        return;
      if ( const auto hit = firstHit( pair, start ) )
        queue.push(
            { .m_pair = &pair, .m_revision = pair.m_revision, .m_hit = *hit } );
    };
    for ( auto& pair : pairs ) predict( pair, 0.F );

    float boundary = 1.F;
    while ( !queue.empty() || boundary < 1.F )
    {
      // Re-evaluate the moving faces when their sweep interval ends.
      if ( boundary < 1.F &&
           ( queue.empty() || queue.top().m_hit.m_fraction >= boundary ) )
      {
        const float time = boundary;
        boundary = 1.F;
        for ( auto& [ index, motion ] : broadPhase.motions() )
        {
          if ( motion.m_pushEnd == time )
          {
            restart( motion, time );
            motion.m_push = {};
            motion.m_pushEnd = 1.F;
            motion.m_pushes = 0;
            motion.m_body.m_newState.m_transform.m_position =
                position( motion, 1.F );
            for ( auto i : motion.m_pairs ) predict( pairs[ i ], time );
          }
          boundary = std::min( boundary, motion.m_pushEnd );
        }
        continue;
      }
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
      const auto massA = collisionMass( a.m_body );
      const auto massB = collisionMass( b.m_body );
      const bool movingSurface =
          ( massA > 0.F || massB > 0.F ) &&
          ( poseMoves( pair.m_a ) || poseMoves( pair.m_b ) ||
            a.m_push != glm::vec3{} || b.m_push != glm::vec3{} );
      bool changedA = ( !movingSurface || massA > 0.F ) &&
                      stop( a, hit.m_fraction, normal );
      bool changedB = ( !movingSurface || massB > 0.F ) &&
                      stop( b, hit.m_fraction, -normal );
      if ( movingSurface )
      {
        const auto correction = surfacePush( pair, hit );
        const auto shareA = share( massA, massB );
        changedA |= push( a, hit, shareA * correction, broadPhase );
        changedB |= push( b, hit, -( 1.F - shareA ) * correction, broadPhase );
        boundary = std::min( boundary, hit.m_endFraction );
      }
      if ( changedA )
        for ( const auto i : a.m_pairs ) predict( pairs[ i ], hit.m_fraction );
      if ( changedB )
        for ( const auto i : b.m_pairs )
          if ( !changedA || ( &pairs[ i ].m_a.m_motion != &a &&
                              &pairs[ i ].m_b.m_motion != &a ) )
            predict( pairs[ i ], hit.m_fraction );
    }
    resolveOverlaps( broadPhase );
  }
}  // namespace engine::game
