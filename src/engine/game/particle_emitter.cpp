#include "engine/game/particle_emitter.h"

#include <memory>

namespace engine::game
{
  auto ParticleEmitter::oldState() const -> const ParticleEmitter*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto ParticleEmitter::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< ParticleEmitter >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
  }

  auto ParticleEmitter::update( double ) -> void
  {
    // TODO: Spawn, integrate and expire particles at fixed ticks; reuse storage
    // to avoid allocating a new object for every short-lived particle.
  }

  auto ParticleEmitter::draw( RenderSubmissionInterface& ) const -> void
  {
    // TODO: Submit live particle batches with previous/current tick states for
    // instancing.
  }
}  // namespace engine::game
