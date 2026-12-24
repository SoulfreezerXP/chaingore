#include "engine/game/decal.h"

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto Decal::update( double ) -> void
  {
    // TODO: Maintain decal lifetime/attachment where needed; projection and
    // blending belong to the renderer.
  }

  auto Decal::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushDecal( this );
  }
}  // namespace engine::game
