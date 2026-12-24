#include "engine/game/decal_emitter.h"

namespace engine::game
{
  auto DecalEmitter::update( double ) -> void
  {
    // TODO: Emit and age decals at fixed ticks, with bounded lifetime/storage.
  }

  auto DecalEmitter::draw( RenderSubmissionInterface& ) const -> void
  {
    // TODO: Submit owned live decals for batched rendering.
  }
}  // namespace engine::game
