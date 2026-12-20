#include "engine/camera.h"

#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <stdexcept>

#include "engine/entity.h"
#include "engine/renderer.h"

namespace engine
{
  auto Camera::setOrthographicHeight( float height ) -> void
  {
    if ( !std::isfinite( height ) || height <= 0.0F )
      throw std::invalid_argument(
          "Orthographic height must be positive and finite" );

    m_orthographicHeight = height;
  }

  auto Camera::orthographicHeight() const -> float
  {
    return m_orthographicHeight;
  }

  auto Camera::track( Entity& target, glm::vec3 offset ) -> void
  {
    if ( !std::isfinite( offset.x ) || !std::isfinite( offset.y ) ||
         !std::isfinite( offset.z ) || offset == glm::vec3{ 0.0F } )
      throw std::invalid_argument( "Tracking offset must be finite and nonzero" );

    target.attachChild( *this );
    if ( parent() != &target )
      throw std::invalid_argument( "Invalid camera tracking target" );

    m_trackingOffset = offset;
    setPosition( target.position() + offset );

    const auto direction = -offset;
    const auto pitch =
        std::atan2( -direction.y, std::hypot( direction.x, direction.z ) );
    const auto yaw = std::atan2( direction.x, direction.z );
    setRotation( { pitch, yaw, 0.0F } );
  }

  auto Camera::update( double ) -> void
  {
    if ( const auto* target = parent(); target != nullptr )
      setPosition( target->position() + m_trackingOffset );
  }

  auto Camera::draw( Renderer& renderer ) const -> void
  {
    // TODO: Replace the placeholder box with optional debug visualization.
    renderer.pushBox( position(), rotation(), dimensions(), glm::vec3{ 1.0F } );
  }
}  // namespace engine
