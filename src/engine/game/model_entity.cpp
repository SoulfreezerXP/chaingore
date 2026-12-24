#include "engine/game/model_entity.h"

#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/game/model.h"
#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  ModelEntity::ModelEntity( std::shared_ptr< const Model > model )
      : m_model{ std::move( model ) }
  {
    if ( !m_model )
      throw std::invalid_argument( "Model entity requires a model" );

    // Reference-pose extent; animation bounds will be maintained at playback.
    setDimensions( m_model->naturalDimensions() );
    setCastsShadow( true );
  }

  auto ModelEntity::model() const -> const Model&
  {
    return *m_model;
  }

  auto ModelEntity::materialOverride() const -> const Material*
  {
    return m_materialOverride.get();
  }

  auto ModelEntity::setMaterialOverride(
      std::shared_ptr< const Material > material ) -> void
  {
    m_materialOverride = std::move( material );
  }

  auto ModelEntity::update( double ) -> void
  {
    // TODO: Advance clip time, sample keyframes and blend clip transitions at
    // fixed ticks. Keep previous/current local bone poses for presentation;
    // shared Model data stays immutable.
  }

  auto ModelEntity::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushModel( this );
  }
}  // namespace engine::game
