#include "engine/game/level.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "collision_handler.h"
#include "decal_system.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_state.h"
#include "engine/game/surface_hit.h"
#include "engine/game/trigger_message.h"
#include "level_registry.h"
#include "particle_system.h"
#include "physics.h"
#include "surface_cache.h"

namespace engine::game
{
  namespace
  {
    class TickGuard
    {
      bool& m_flag;

    public:
      explicit TickGuard( bool& flag ) : m_flag{ flag }
      {
        m_flag = true;
      }
      ~TickGuard()
      {
        m_flag = false;
      }
    };
  }  // namespace

  Level::Level()
      : m_registry{ std::make_unique< LevelRegistry >() },
        m_particleSystem{ std::make_unique< ParticleSystem >() },
        m_decalSystem{ std::make_unique< DecalSystem >() }
  {
  }
  Level::~Level() = default;
  Level::Level( Level&& ) noexcept = default;
  auto Level::operator=( Level&& ) noexcept -> Level& = default;

  auto Level::add( std::unique_ptr< Entity > entity ) -> void
  {
    if ( !entity )
      throw std::invalid_argument( "Level requires a non-null entity" );

    if ( m_updating )
      throw std::logic_error( "Cannot add entities during a tick" );

    m_registry->update( m_entities.size(), *entity,
                        entity->m_states[ m_oldStateIndex ] );
    m_entities.push_back( std::move( entity ) );
    m_children.emplace_back();
    m_byId.emplace( m_entities.back()->id(), m_entities.size() - 1 );
  }

  auto Level::setGravity( glm::vec3 gravity ) -> void
  {
    if ( m_updating )
      throw std::logic_error( "Cannot change gravity during a tick" );
    if ( !std::isfinite( gravity.x ) || !std::isfinite( gravity.y ) ||
         !std::isfinite( gravity.z ) )
      throw std::invalid_argument( "Gravity must be finite" );
    m_gravity = gravity;
  }

  auto Level::state( EntityId id ) const -> const EntityState&
  {
    return m_entities[ m_byId.at( id ) ]->m_states[ m_oldStateIndex ];
  }

  auto Level::dimensions( EntityId id ) const -> glm::vec3
  {
    const auto& entity = *m_entities[ m_byId.at( id ) ];
    const auto& current = entity.m_states[ m_oldStateIndex ];
    const auto* model = dynamic_cast< const ModelEntity* >( &entity );
    if ( !model || !current.m_animation )
      return current.m_geometry.m_dimensions;
    const auto found = m_poseDimensions.find( id );
    if ( found != m_poseDimensions.end() )
      return found->second;
    const auto size =
        currentDimensions( *model->m_model, renderState( current ) );
    m_poseDimensions.emplace( id, size );
    return size;
  }

  auto Level::previousState( EntityId id ) const -> const EntityState&
  {
    if ( !m_previousValid )
      throw std::logic_error( "Previous state buffer unavailable" );
    return m_entities[ m_byId.at( id ) ]->m_states[ getNewStateIndex() ];
  }

  auto Level::hasLineOfSight( EntityId from, EntityId to,
                              glm::vec3 startOffset ) const -> bool
  {
    const auto origin = worldCenter( state( from ).m_transform ) + startOffset;
    const auto end = worldCenter( state( to ).m_transform );
    const auto low = glm::min( origin, end );
    const auto high = glm::max( origin, end );
    for ( const auto index : m_registry->query( low, high ) )
    {
      const auto& entity = m_entities[ index ];
      if ( entity->id() == from || entity->id() == to )
        continue;
      const auto& snapshot = entity->m_states[ m_oldStateIndex ];
      for ( const auto& shape : snapshot.m_geometry.m_collisionMesh )
      {
        if ( !hasCollisionShapeAttribute( shape,
                                          CollisionShapeAttribute::Solid ) )
          continue;
        // A pivot sphere bounds a uniformly scaled box. Unequal scales
        // can enlarge the enclosing box of a locally rotated shape.
        const auto& transform = snapshot.m_transform;
        const auto scale = transform.m_scale;
        if ( scale.x == scale.y && scale.x == scale.z )
        {
          const auto radius =
              std::abs( scale.x ) *
              ( glm::length( shape.m_position - transform.m_pivot ) +
                .5F * glm::length( shape.m_dimensions ) );
          const auto p = transform.m_position;
          if ( p.x + radius < low.x || p.x - radius > high.x ||
               p.z + radius < low.z || p.z - radius > high.z )
            continue;
        }
        const auto box = worldOrientedBox( renderState( snapshot ), shape );
        if ( intersectSegment( box, origin, end ) )
          return false;
      }
    }
    return true;
  }

  auto Level::traceSegment( glm::vec3 from, glm::vec3 to,
                            EntityId ignore ) const
      -> std::optional< SurfaceHit >
  {
    SurfaceCache cache;
    return traceSegment( from, to, ignore, cache );
  }

  auto Level::traceSegment( glm::vec3 from, glm::vec3 to, EntityId ignore,
                            SurfaceCache& cache ) const
      -> std::optional< SurfaceHit >
  {
    if ( from == to )
      return {};
    const auto low = glm::min( from, to );
    const auto high = glm::max( from, to );
    const auto [ group, inserted ] =
        cache.m_surfaces.try_emplace( SurfaceCache::Range{
            LevelRegistry::cell( low ), LevelRegistry::cell( high ) } );
    auto& surfaces = group->second;
    if ( inserted )
    {
      const auto candidates = m_registry->query( low, high );
      surfaces.reserve( candidates.size() );
      for ( const auto index : candidates )
      {
        const auto& entity = *m_entities[ index ];
        const auto& state = entity.m_states[ m_oldStateIndex ];
        const auto surface = state.m_appearance.m_decalSurface;
        const auto add = [ & ]( const CollisionShape& shape,
                                bool accepts ) -> void
        {
          const auto box = worldOrientedBox( renderState( state ), shape );
          surfaces.push_back( { .m_bounds = LevelRegistry::bounds( box ),
                                .m_box = box,
                                .m_owner = entity.id(),
                                .m_rotateWithEntity = shape.m_rotateWithEntity,
                                .m_receivesDecals = accepts } );
        };
        if ( surface == DecalSurface::Box && state.m_appearance.m_visible )
          add( { .m_dimensions = state.m_geometry.m_dimensions }, true );
        for ( const auto& shape : state.m_geometry.m_collisionMesh )
          if ( hasCollisionShapeAttribute( shape,
                                           CollisionShapeAttribute::Solid ) )
            add( shape, surface == DecalSurface::CollisionMesh );
      }
    }
    std::optional< SurfaceHit > result;
    float closest = 1.F;
    for ( const auto& surface : surfaces )
    {
      const auto& bounds = surface.m_bounds;
      if ( surface.m_owner == ignore || high.y < bounds.m_minimum.y ||
           low.y > bounds.m_maximum.y || high.x < bounds.m_minimum.x ||
           low.x > bounds.m_maximum.x || high.z < bounds.m_minimum.z ||
           low.z > bounds.m_maximum.z )
        continue;
      const auto hit = intersectSegment( surface.m_box, from, to );
      if ( !hit || hit->m_fraction < 0.F || hit->m_fraction > closest ||
           ( result && hit->m_fraction == closest ) )
        continue;
      closest = hit->m_fraction;
      result = SurfaceHit{ .m_entityId = surface.m_owner,
                           .m_point = glm::mix( from, to, closest ),
                           .m_normal = hit->m_normal,
                           .m_up = hit->m_up,
                           .m_rotateWithEntity = surface.m_rotateWithEntity,
                           .m_receivesDecals = surface.m_receivesDecals };
    }
    return result;
  }

  auto Level::sendTriggerMessage( EntityId target,
                                  TriggerContextId context ) const -> void
  {
    if ( !m_updating || !m_sender )
      throw std::logic_error( "Send signals only from update()" );
    if ( !m_byId.contains( target ) )
      throw std::invalid_argument( "Signal target is outside this level" );
    m_signals.push_back( { .m_sourceId = m_sender,
                           .m_targetId = target,
                           .m_type = TriggerType::Signal,
                           .m_contextId = context } );
  }

  auto Level::updateEntities( double deltaTime ) -> void
  {
    const auto newStateIndex = getNewStateIndex();
    selectFamilies();
    const auto updateEntity = [ & ]( std::size_t index ) -> void
    {
      auto& entity = *m_entities[ index ];
      const auto& oldState = entity.m_states[ m_oldStateIndex ];
      if ( oldState.m_updatePolicy == UpdatePolicy::Never )
        return;
      m_sender = entity.id();
      UpdateState newState{ entity.m_states[ newStateIndex ], *this, index };
      entity.update( deltaTime, *this, oldState, newState );
    };
    for ( const auto index : m_writtenEntities )
      if ( !m_children[ index ] )
        updateEntity( index );
    for ( const auto index : m_childOrder )
    {
      auto& link = *m_children[ index ];
      link.m_local = link.m_previous;
      if ( std::ranges::binary_search( m_writtenEntities, index ) )
        updateEntity( index );
    }
    m_sender = {};
  }

  auto Level::update( double deltaTime,
                      const std::optional< glm::mat4 >& viewProjection ) -> void
  {
    if ( m_updating )
      throw std::logic_error( "Recursive level update" );
    if ( !std::isfinite( deltaTime ) || deltaTime < 0.0 )
      throw std::invalid_argument( "Invalid tick duration" );

    const TickGuard guard{ m_updating };

    m_previousValid = false;
    m_signals.clear();
    clearEntitiesForLevelRegistryUpdate();
    prepareNewStates();
    m_writtenEntities = m_registry->updateCandidates( viewProjection );
    const auto newStateIndex = getNewStateIndex();

    updateEntities( deltaTime );

    // Only movers, their neighbours and explicit recipients need a body.
    // Map nodes keep the references stable when a push reaches a new cell.
    std::map< std::size_t, CollisionBody > bodies;
    const auto bodyAt = [ & ]( std::size_t index ) -> CollisionBody&
    {
      if ( const auto found = bodies.find( index ); found != bodies.end() )
        return found->second;
      const bool inRegion =
          std::ranges::binary_search( m_writtenEntities, index );
      return bodies.emplace( index, prepareBody( index, inRegion ) )
          .first->second;
    };

    for ( const auto index : m_writtenEntities )
    {
      auto& states = m_entities[ index ]->m_states;
      const auto& oldState = states[ m_oldStateIndex ];
      auto& newState = states[ newStateIndex ];
      if ( m_children[ index ] ||
           oldState.m_updatePolicy == UpdatePolicy::Never )
        continue;
      const auto step = Physics::integrate( oldState, newState, m_gravity,
                                            static_cast< float >( deltaTime ) );
      // A curved path can return to its starting point within one tick.
      if ( step.m_linear != glm::vec3{} || step.m_quadratic != glm::vec3{} ||
           oldState.m_transform.m_rotation != newState.m_transform.m_rotation )
      {
        addEntityForLevelRegistryUpdate( index );
        bodyAt( index ).m_step = step;
      }
    }

    for ( auto index : m_childOrder )
    {
      auto& link = *m_children[ index ];
      // Dormant families are already registered at their world poses.
      if ( !std::ranges::binary_search( m_writtenEntities, index ) )
      {
        link.m_path.clear();
        continue;
      }
      auto& child = bodyAt( index );
      auto& root = bodyAt( link.m_root );
      child.m_root = link.m_root;
      root.m_parts.push_back( &child );
      preparePath( index, false );
      child.m_path = link.m_path;
      if ( m_registryUpdates.contains( index ) ||
           m_registryUpdates.contains( link.m_parent ) )
        addEntityForLevelRegistryUpdate( link.m_root );
    }

    for ( const auto& signal : m_signals )
      bodyAt( m_byId.at( signal.m_targetId ) ).m_messages.push_back( signal );
    CollisionHandler::resolve( m_registryUpdates, *m_registry, bodyAt );

    // Resolve the shared motion once. Each child keeps its own pose, mesh
    // and message batch. Publish the corrected pose before any callbacks.
    for ( auto index : m_childOrder )
    {
      auto& link = *m_children[ index ];
      if ( link.m_path.empty() )
        continue;
      auto& child = bodyAt( index );
      auto& state = child.m_newState;
      auto& root = link.m_path.front().m_to;
      root = bodyAt( link.m_root ).m_newState.m_transform;
      const auto pose = samplePath( link.m_path, 1.F, root.m_position );
      if ( state.m_transform != pose )
      {
        state.m_transform = pose;
        state.m_dirty = true;
        addEntityForLevelRegistryUpdate( index );
      }
    }

    // Even an off-screen child may be hit by a moving neighbour.
    for ( const auto& [ index, body ] : bodies )
    {
      if ( !m_children[ index ] || body.m_messages.empty() )
        continue;
      auto& parent = bodyAt( m_children[ index ]->m_parent );
      for ( const auto& message : body.m_messages )
        if ( message.m_type == TriggerType::Contact )
          parent.m_childContacts.push_back( message );
    }

    for ( auto& [ index, body ] : bodies )
    {
      if ( !body.m_simulated )
        m_writtenEntities.push_back( index );
      if ( body.m_messages.empty() && body.m_childContacts.empty() )
        continue;
      auto& state = body.m_newState;
      body.m_entity.onTrigger( body.m_messages,
                               { .m_transform = state.m_transform,
                                 .m_physics = state.m_physics,
                                 .m_animation = state.m_animation,
                                 .m_geometry = state.m_geometry,
                                 .m_appearance = state.m_appearance,
                                 .m_updatePolicy = state.m_updatePolicy,
                                 .m_childContacts = body.m_childContacts } );

      // TriggerState exposes these three fields by writable reference.
      const auto& oldState = body.m_oldState;
      if ( !state.m_dirty )
        state.m_dirty = state.m_physics != oldState.m_physics ||
                        state.m_appearance != oldState.m_appearance ||
                        state.m_updatePolicy != oldState.m_updatePolicy;
    }

    for ( auto index : m_childOrder )
      m_children[ index ]->m_previous = m_children[ index ]->m_local;
    trackChanges();
    swapStateIndices();
    updateRegistry();
    m_previousValid = true;
    // Effects see the final pose, including cuts and trigger visibility.
    m_decalSystem->update( *this, deltaTime );
    m_particleSystem->update( *this, deltaTime );
  }

  auto Level::draw( DrawInterface& renderer,
                    const std::optional< glm::mat4 >& viewProjection ) const
      -> void
  {
    if ( !m_previousValid )
      throw std::logic_error( "Cannot draw an unpublished tick" );

    const bool modelsOnly = renderer.modelsOnly();
    for ( const auto index :
          m_registry->drawCandidates( viewProjection, modelsOnly ) )
    {
      const auto& entity = m_entities[ index ];
      const auto& current = entity->m_states[ m_oldStateIndex ];
      if ( !current.m_appearance.m_visible )
        continue;
      const auto& before = entity->m_states[ getNewStateIndex() ];
      if ( !m_children[ index ] )
      {
        entity->draw( renderer, { .m_previous = renderState( before ),
                                  .m_current = renderState( current ) } );
        continue;
      }
      drawChild( renderer, index );
    }
    if ( !modelsOnly )
    {
      m_decalSystem->draw( renderer );
      m_particleSystem->draw( *this, renderer );
    }
  }

  auto Level::prepareBody( std::size_t index, bool inRegion ) -> CollisionBody
  {
    auto& entity = *m_entities[ index ];
    const auto& oldState = entity.m_states[ m_oldStateIndex ];
    return { .m_entity = entity,
             .m_oldState = oldState,
             .m_newState = entity.m_states[ getNewStateIndex() ],
             .m_step = {},
             .m_simulated = inRegion };
  }

  auto Level::clearEntitiesForLevelRegistryUpdate() -> void
  {
    m_registryUpdates.clear();
  }

  auto Level::addEntityForLevelRegistryUpdate( std::size_t index ) -> void
  {
    m_registryUpdates.insert( index );
  }

  auto Level::updateRegistry() -> void
  {
    for ( const auto index : m_registryUpdates )
    {
      const auto& entity = *m_entities[ index ];
      m_registry->update( index, entity, entity.m_states[ m_oldStateIndex ] );
    }
  }

  auto Level::getNewStateIndex() const noexcept -> std::size_t
  {
    return 1U - m_oldStateIndex;
  }

  auto Level::prepareNewStates() -> void
  {
    const auto newStateIndex = getNewStateIndex();
    for ( const auto index : m_writtenEntities )
    {
      auto& states = m_entities[ index ]->m_states;
      states[ newStateIndex ] = states[ m_oldStateIndex ];
    }
    m_writtenEntities.clear();
  }

  // Keep only the indices that need a copy at the start of the next tick.
  // Until this point the full list also lets a failed tick be retried.
  auto Level::trackChanges() -> void
  {
    const auto newStateIndex = getNewStateIndex();
    std::size_t dirtyCount = 0;
    for ( const auto index : m_writtenEntities )
    {
      auto& states = m_entities[ index ]->m_states;
      auto& newState = states[ newStateIndex ];
      if ( !newState.m_dirty )
        continue;
      newState.m_dirty = false;
      m_writtenEntities[ dirtyCount++ ] = index;
      // These affect selection but do not initiate a collision sweep.
      const auto& oldState = states[ m_oldStateIndex ];
      if ( oldState.m_updatePolicy != newState.m_updatePolicy ||
           oldState.m_appearance.m_castsShadow !=
               newState.m_appearance.m_castsShadow )
        addEntityForLevelRegistryUpdate( index );
    }
    m_writtenEntities.resize( dirtyCount );
  }

  auto Level::swapStateIndices() noexcept -> void
  {
    m_poseDimensions.clear();
    m_oldStateIndex = getNewStateIndex();
  }
}  // namespace engine::game
