#include "engine/game_ext/level.h"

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
#include "engine/game/collision_mesh.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/scene_renderer.h"
#include "engine/game_ext/trigger_message.h"
#include "level_registry.h"
#include "physics.h"

namespace engine::game_ext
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

    // Clip the segment in [0,1] against the three oriented slab pairs.
    auto intersectsSegment( const game::OrientedBox& box, glm::vec3 origin,
                            glm::vec3 delta ) -> bool
    {
      float enter = 0.F, exit = 1.F;
      for ( int i = 0; i < 3 && enter <= exit; ++i )
      {
        const auto& axis = box.m_axes[ static_cast< std::size_t >( i ) ];
        const auto distance = glm::dot( box.m_center - origin, axis );
        const auto extent = box.m_halfExtent[ i ];
        const auto speed = glm::dot( delta, axis );
        if ( std::abs( speed ) < 1.e-6F )
        {
          if ( std::abs( distance ) > extent )
            return false;
          continue;
        }
        const auto a = ( distance - extent ) / speed;
        const auto b = ( distance + extent ) / speed;
        enter = std::max( enter, std::min( a, b ) );
        exit = std::min( exit, std::max( a, b ) );
      }
      return enter <= exit;
    }

  }  // namespace

  Level::Level() : m_registry{ std::make_unique< LevelRegistry >() }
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

  auto Level::hasLineOfSight( EntityId from, EntityId to ) const -> bool
  {
    const auto origin = state( from ).m_transform.m_position;
    const auto end = state( to ).m_transform.m_position;
    const auto delta = end - origin;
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
              std::abs( scale.x ) * ( glm::length( shape.m_position ) +
                                      .5F * glm::length( shape.m_dimensions ) );
          const auto p = transform.m_position;
          if ( p.x + radius < low.x || p.x - radius > high.x ||
               p.z + radius < low.z || p.z - radius > high.z )
            continue;
        }
        const auto box = worldOrientedBox( renderState( snapshot ), shape );
        if ( intersectsSegment( box, origin, delta ) )
          return false;
      }
    }
    return true;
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

    for ( const auto index : m_writtenEntities )
    {
      auto& entity = *m_entities[ index ];
      const auto& oldState = entity.m_states[ m_oldStateIndex ];
      m_sender = entity.id();
      UpdateState newState{ entity.m_states[ newStateIndex ], *this, index };
      entity.update( deltaTime, *this, oldState, newState );
    }
    m_sender = {};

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

    for ( const auto& signal : m_signals )
      bodyAt( m_byId.at( signal.m_targetId ) ).m_messages.push_back( signal );
    CollisionHandler::resolve( m_registryUpdates, *m_registry, bodyAt );

    for ( auto& [ index, body ] : bodies )
    {
      if ( body.m_messages.empty() )
        continue;
      if ( !body.m_simulated )
        m_writtenEntities.push_back( index );
      auto& state = body.m_newState;
      body.m_entity.onTrigger( body.m_messages,
                               { .m_transform = state.m_transform,
                                 .m_physics = state.m_physics,
                                 .m_animation = state.m_animation,
                                 .m_geometry = state.m_geometry,
                                 .m_appearance = state.m_appearance,
                                 .m_updatePolicy = state.m_updatePolicy } );

      // TriggerState exposes these three fields by writable reference.
      const auto& oldState = body.m_oldState;
      if ( !state.m_dirty )
        state.m_dirty = state.m_physics != oldState.m_physics ||
                        state.m_appearance != oldState.m_appearance ||
                        state.m_updatePolicy != oldState.m_updatePolicy;
    }

    trackChanges();
    swapStateIndices();
    updateRegistry();
    m_previousValid = true;
  }

  auto Level::draw( SceneRenderer& renderer,
                    const std::optional< glm::mat4 >& viewProjection ) const
      -> void
  {
    if ( !m_previousValid )
      throw std::logic_error( "Cannot draw an unpublished tick" );

    for ( const auto index : m_registry->drawCandidates( viewProjection ) )
    {
      const auto& entity = m_entities[ index ];
      const auto& current = entity->m_states[ m_oldStateIndex ];
      if ( current.m_appearance.m_visible )
        entity->draw( renderer, { .m_previous = renderState(
                                      entity->m_states[ getNewStateIndex() ] ),
                                  .m_current = renderState( current ) } );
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
}  // namespace engine::game_ext
