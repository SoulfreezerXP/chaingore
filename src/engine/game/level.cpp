#include "engine/game/level.h"

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <utility>

#include "collision_handler.h"
#include "engine/game/collidable.h"
#include "engine/game/entity.h"
#include "engine/game/trigger.h"
#include "level_registry.h"
#include "trigger_queue.h"

namespace engine::game
{
  Level::Level()
      : m_levelRegistry{ std::make_unique< LevelRegistry >() },
        m_triggerQueue{ std::make_unique< TriggerQueue >() },
        m_collisionHandler{ std::make_unique< CollisionHandler >( *m_levelRegistry, *m_triggerQueue ) }
  {
  }

  Level::~Level() = default;

  Level::Level( Level&& other ) noexcept
      : m_entities{ std::move( other.m_entities ) },
        m_levelRegistry{ std::move( other.m_levelRegistry ) },
        m_triggerQueue{ std::move( other.m_triggerQueue ) },
        m_collisionHandler{ std::move( other.m_collisionHandler ) },
        m_oldStatesToSave{ std::move( other.m_oldStatesToSave ) }
  {
    for ( const auto& entity : m_entities )
      entity->m_level = this;
  }

  auto Level::operator=( Level&& other ) noexcept -> Level&
  {
    if ( this != &other )
    {
      m_entities = std::move( other.m_entities );
      m_collisionHandler = std::move( other.m_collisionHandler );
      m_levelRegistry = std::move( other.m_levelRegistry );
      m_triggerQueue = std::move( other.m_triggerQueue );
      m_oldStatesToSave = std::move( other.m_oldStatesToSave );
      for ( const auto& entity : m_entities )
        entity->m_level = this;
    }

    return *this;
  }

  auto Level::add( std::unique_ptr< Entity > entity ) -> void
  {
    if ( !entity )
      throw std::invalid_argument( "Level requires a non-null entity" );

    m_entities.push_back( std::move( entity ) );
    auto& added = *m_entities.back();
    added.m_level = this;
    m_levelRegistry->add( added );
    m_oldStatesToSave.insert( &added );
    m_collisionHandler->updateCollisions( added );
  }

  auto Level::updateLevelRegistry( Entity& entity ) -> void
  {
    m_levelRegistry->update( entity );
    m_oldStatesToSave.insert( &entity );
  }

  auto Level::updateCollisionState( Entity& entity ) -> void
  {
    updateLevelRegistry( entity );
    m_collisionHandler->updateCollisions( entity );
  }

  auto Level::resolveMovement( Entity& entity, const Collidable& collidable,
                               glm::vec3 targetPosition ) -> glm::vec3
  {
    const auto result = m_collisionHandler->resolveMovement( entity, collidable, targetPosition );

    entity.setVelocity( result.m_velocity );

    return result.m_position;
  }

  auto Level::queueTrigger( Entity& source, Entity& target, TriggerType type ) -> void
  {
    m_triggerQueue->push( source, target, type );
  }

  auto Level::saveOldStates() -> void
  {
    for ( auto* entity : m_oldStatesToSave )
      entity->saveOldState();

    m_oldStatesToSave.clear();
  }

  auto Level::update( double deltaTime, const Camera* camera, float aspectRatio ) -> void
  {
    for ( auto* entity : m_levelRegistry->updateCandidates( camera, aspectRatio ) )
    {
      entity->update( deltaTime );
      m_oldStatesToSave.insert( entity );
    }

    // Deliver queued triggers only after all entity updates have completed.
    m_triggerQueue->dispatch();
  }

  auto Level::draw( RenderSubmissionInterface& renderer, const Camera* camera,
                    float aspectRatio ) const -> void
  {
    for ( auto* entity : m_levelRegistry->drawCandidates( camera, aspectRatio ) )
      if ( entity->isVisible() )
      {
        entity->draw( renderer );
        m_oldStatesToSave.insert( entity );
      }
  }
}  // namespace engine::game
