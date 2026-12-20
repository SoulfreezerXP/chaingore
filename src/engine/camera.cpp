#include "engine/camera.h"

#include <glm/ext/vector_float3.hpp>

#include "engine/renderer.h"

namespace engine
{
  auto Camera::update( double ) -> void
  {
    // TODO: Update camera tracking at fixed ticks; interpolate its presentation
    // in the renderer, not its authoritative simulation transform.
  }

  auto Camera::draw( Renderer& renderer ) const -> void
  {
    // TODO: Replace the placeholder box with optional debug visualization.
    renderer.pushBox( position(), rotation(), dimensions(),
                      glm::vec3{ 1.0F } );
  }
}  // namespace engine
