#include "engine/game/level.h"

#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/game/entity.h"
#include "level_registry.h"

namespace engine::game
{
  Level::Level() : m_levelRegistry{ std::make_unique< LevelRegistry >() }
  {
  }

  Level::~Level() = default;

  Level::Level( Level&& other ) noexcept
      : m_entities{ std::move( other.m_entities ) },
        m_levelRegistry{ std::move( other.m_levelRegistry ) },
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
      m_levelRegistry = std::move( other.m_levelRegistry );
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
  }

  auto Level::updateLevelRegistry( Entity& entity ) -> void
  {
    m_levelRegistry->update( entity );
    m_oldStatesToSave.insert( &entity );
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
