#include "engine/game_ext/level.h"

#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "collision_handler.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/scene_renderer.h"
#include "engine/game_ext/trigger_message.h"
#include "physics.h"

namespace engine::game_ext
{
  auto Level::add( std::unique_ptr< Entity > entity ) -> void
  {
    if ( !entity )
      throw std::invalid_argument( "Level requires a non-null entity" );

    if ( m_updating )
      throw std::logic_error( "Cannot add entities during a tick" );

    m_entities.push_back( std::move( entity ) );
    const auto& added = m_entities.back();
    m_byId.emplace( added->id(), added.get() );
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
    return m_byId.at( id )->m_states[ m_oldStateIndex ];
  }

  auto Level::previousState( EntityId id ) const -> const EntityState&
  {
    if ( !m_previousValid )
      throw std::logic_error( "Previous state buffer unavailable" );
    return m_byId.at( id )->m_states[ newStateIndex() ];
  }

  auto Level::update( double deltaTime ) -> void
  {
    if ( m_updating )
      throw std::logic_error( "Recursive level update" );
    if ( !std::isfinite( deltaTime ) || deltaTime < 0.0 )
      throw std::invalid_argument( "Invalid tick duration" );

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

    const TickGuard guard{ m_updating };

    m_previousValid = false;
    prepareNewStates();
    const auto old = m_oldStateIndex;
    const auto next = newStateIndex();
    for ( const auto& entity : m_entities )
      entity->update( deltaTime, *this, entity->m_states[ old ],
                      entity->m_states[ next ] );

    std::vector< CollisionBody > bodies;
    const auto dt = static_cast< float >( deltaTime );
    for ( const auto& entity : m_entities )
    {
      const auto& start = entity->m_states[ old ];
      auto& target = entity->m_states[ next ];
      const auto step = Physics::integrate( start, target, m_gravity, dt );
      if ( !target.m_geometry.m_collisionMesh.empty() )
        bodies.push_back( { .m_entity = *entity,
                            .m_start = start,
                            .m_next = target,
                            .m_step = step } );
    }
    CollisionHandler::resolve( bodies );

    for ( const auto& body : bodies )
    {
      if ( body.m_messages.empty() )
        continue;
      auto& state = body.m_next;
      body.m_entity.onTrigger( body.m_messages,
                               { .m_transform = state.m_transform,
                                 .m_physics = state.m_physics,
                                 .m_animation = state.m_animation,
                                 .m_geometry = state.m_geometry,
                                 .m_appearance = state.m_appearance } );
    }

    swapStateIndices();
    m_previousValid = true;
  }

  auto Level::draw( SceneRenderer& renderer ) const -> void
  {
    if ( !m_previousValid )
      throw std::logic_error( "Cannot draw an unpublished tick" );

    for ( const auto& entity : m_entities )
    {
      const auto& current = entity->m_states[ m_oldStateIndex ];
      if ( current.m_appearance.m_visible )
        entity->draw(
            renderer,
            { .m_previous = renderState( entity->m_states[ newStateIndex() ] ),
              .m_current = renderState( current ) } );
    }
  }

  auto Level::newStateIndex() const noexcept -> std::size_t
  {
    return 1U - m_oldStateIndex;
  }

  auto Level::prepareNewStates() -> void
  {
    const auto next = newStateIndex();
    for ( const auto& entity : m_entities )
      entity->m_states[ next ] = entity->m_states[ m_oldStateIndex ];
  }

  auto Level::swapStateIndices() noexcept -> void
  {
    m_oldStateIndex = newStateIndex();
  }
}  // namespace engine::game_ext
