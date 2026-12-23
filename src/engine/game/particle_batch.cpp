#include "engine/game/particle_batch.h"

#include <memory>

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto ParticleBatch::oldState() const -> const ParticleBatch*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto ParticleBatch::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< ParticleBatch >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
  }

  auto ParticleBatch::update( double ) -> void
  {
  }

  auto ParticleBatch::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushParticles( this );
  }
}  // namespace engine::game
