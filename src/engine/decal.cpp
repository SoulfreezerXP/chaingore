#include "engine/decal.h"

#include "engine/renderer.h"

namespace engine
{
  auto Decal::update( double ) -> void
  {
  }

  auto Decal::draw( Renderer& renderer ) const -> void
  {
    renderer.pushDecal( *this );
  }
}  // namespace engine
