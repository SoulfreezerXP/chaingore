#include "engine/decal.h"

#include "engine/renderer.h"

namespace engine
{
  auto Decal::update( double ) -> void
  {
    // TODO: Maintain decal lifetime/attachment where needed; projection and
    // blending belong to the renderer.
  }

  auto Decal::draw( Renderer& renderer ) const -> void
  {
    renderer.pushDecal( *this );
  }
}  // namespace engine
