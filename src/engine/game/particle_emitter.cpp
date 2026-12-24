#include "engine/game/particle_emitter.h"

namespace engine::game
{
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
