#include "engine/game/level.h"

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "collision_handler.h"
#include "decal_system.h"
#include "engine/game/entity.h"
#include "engine/game/render_submission_interface.h"
#include "particle_system.h"
#include "engine/game/surface_hit.h"
#include "engine/game/trigger.h"
#include "level_registry.h"
#include "trigger_queue.h"

namespace engine::game
{
  Level::Level()
      : m_levelRegistry{ std::make_unique< LevelRegistry >() },
        m_triggerQueue{ std::make_unique< TriggerQueue >() },
        m_collisionHandler{ std::make_unique< CollisionHandler >(
            *m_levelRegistry, *m_triggerQueue ) },
        m_particleSystem{ std::make_unique< ParticleSystem >() },
        m_decalSystem{ std::make_unique< DecalSystem >() }
  {
  }

  Level::~Level() = default;

  Level::Level( Level&& other ) noexcept
      : m_entities{ std::move( other.m_entities ) },
        m_levelRegistry{ std::move( other.m_levelRegistry ) },
        m_triggerQueue{ std::move( other.m_triggerQueue ) },
        m_collisionHandler{ std::move( other.m_collisionHandler ) },
        m_particleSystem{ std::move( other.m_particleSystem ) },
        m_decalSystem{ std::move( other.m_decalSystem ) }
  {
    for ( const auto& entity : m_entities ) entity->bindToLevel( *this );
  }

  auto Level::operator=( Level&& other ) noexcept -> Level&
  {
    if ( this != &other )
    {
      m_entities = std::move( other.m_entities );
      m_particleSystem = std::move( other.m_particleSystem );
      m_decalSystem = std::move( other.m_decalSystem );
      m_collisionHandler = std::move( other.m_collisionHandler );
      m_levelRegistry = std::move( other.m_levelRegistry );
      m_triggerQueue = std::move( other.m_triggerQueue );
      for ( const auto& entity : m_entities ) entity->bindToLevel( *this );
    }

    return *this;
  }

  auto Level::add( std::unique_ptr< Entity > entity ) -> void
  {
    if ( !entity )
      throw std::invalid_argument( "Level requires a non-null entity" );

    m_entities.push_back( std::move( entity ) );
    auto& added = *m_entities.back();
    added.bindToLevel( *this );
    m_levelRegistry->add( added );
    if ( added.collisionMode() != Entity::CollisionMode::QueryOnly )
      m_collisionHandler->updateCollisions( added );
  }

  auto Level::updateLevelRegistry( Entity& entity ) -> void
  {
    m_levelRegistry->update( entity );
  }

  auto Level::updateContacts( Entity& entity ) -> void
  {
    m_collisionHandler->updateCollisions( entity );
  }

  auto Level::resolveMovement( Entity& entity,
                               glm::vec3 targetPosition ) -> glm::vec3
  {
    const auto result = m_collisionHandler->resolveMovement( entity, targetPosition );

    entity.setVelocity( result.m_velocity );

    return result.m_position;
  }

  auto Level::queueTrigger( Entity& source, Entity& target, TriggerType type ) -> void
  {
    m_triggerQueue->push( source, target, type );
  }

  auto Level::traceSegment( glm::vec3 from, glm::vec3 to,
                            const Entity* ignore ) const
      -> std::optional< SurfaceHit >
  {
    return m_collisionHandler->traceSegment( from, to, ignore );
  }

  auto Level::update( double deltaTime, const Camera* camera, float aspectRatio ) -> void
  {
    for ( auto* entity : m_levelRegistry->updateCandidates( camera, aspectRatio ) )
      entity->update( deltaTime );

    // Expiry continues outside the view. New contacts start at age zero.
    m_decalSystem->update( deltaTime );
    m_particleSystem->update( *this, deltaTime );

    // Deliver queued triggers only after all entity updates have completed.
    m_triggerQueue->dispatch();
  }

  auto Level::draw( RenderSubmissionInterface& renderer, const Camera* camera,
                    float aspectRatio ) const -> void
  {
    const auto candidates = m_levelRegistry->drawCandidates( camera, aspectRatio );
    renderer.pushCollisionDebug( candidates );
    for ( auto* entity : candidates )
      if ( entity->isVisible() )
        entity->draw( renderer );
    m_decalSystem->draw( renderer );
    m_particleSystem->draw( renderer );
  }
}  // namespace engine::game
