#include "engine/light.h"

#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <stdexcept>

#include "engine/renderer.h"
#include "engine/spatial_bounds.h"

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

  auto Light::radius() const -> float
  {
    return m_radius;
  }

  auto Light::setRadius( float radius ) -> void
  {
    if ( !std::isfinite( radius ) || radius < 0.0F )
      throw std::invalid_argument( "Light radius must be finite and non-negative" );
    m_radius = radius;
    notifySpatialChange();
  }

  auto Light::visualBounds() const -> SpatialBounds
  {
    const glm::vec3 extent{ m_radius };
    return { .m_minimum = position() - extent,
             .m_maximum = position() + extent };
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
