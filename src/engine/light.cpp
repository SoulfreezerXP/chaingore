#include "engine/light.h"

#include <glm/ext/vector_float3.hpp>

#include "engine/renderer.h"

namespace engine
{
  auto Light::color() const -> glm::vec3
  {
    return m_color;
  }

  auto Light::setColor( glm::vec3 color ) -> void
  {
    m_color = color;
  }

  auto Light::update( double ) -> void
  {
    // TODO: Update dynamic light behavior when needed, independently of
    // shading.
  }

  auto Light::draw( Renderer& renderer ) const -> void
  {
    renderer.pushLight( *this );
    // TODO: Keep the light's box only as optional debug visualization.
    renderer.pushBox( position(), rotation(), dimensions(), m_color );
  }
}  // namespace engine
