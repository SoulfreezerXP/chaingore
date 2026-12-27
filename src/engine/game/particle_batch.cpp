#include "engine/game/particle_batch.h"

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto ParticleBatch::update( double ) -> void
  {
  }

  auto ParticleBatch::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushParticleBatch( this );
  }
}  // namespace engine::game
