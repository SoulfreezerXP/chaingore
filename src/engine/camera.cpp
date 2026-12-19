#include "engine/camera.h"

#include <glm/ext/vector_float3.hpp>

#include "engine/renderer.h"

namespace engine
{
  auto Camera::update( double ) -> void
  {
  }

  auto Camera::draw( Renderer& renderer ) const -> void
  {
    renderer.pushBox( position(), rotation(), dimensions(),
                      glm::vec3{ 1.0F } );
  }
}  // namespace engine
