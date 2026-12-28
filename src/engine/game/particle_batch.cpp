#include "engine/game/particle_batch.h"

#include <span>

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto ParticleBatch::setInstances( std::span< const Instance > instances )
      -> void
  {
    m_instances = instances;
  }

  auto ParticleBatch::instances() const -> std::span< const Instance >
  {
    return m_instances;
  }

  auto ParticleBatch::update( double ) -> void
  {
  }

  auto ParticleBatch::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushParticleBatch( this );
  }
}  // namespace engine::game
