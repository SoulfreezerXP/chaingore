#include "engine/game/light.h"

#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <numbers>
#include <stdexcept>

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto Light::type() const -> LightType
  {
    return m_type;
  }

  auto Light::setType( LightType type ) -> void
  {
    if ( m_type != type )
    {
      m_type = type;
      updateLevelRegistry();
    }
  }

  auto Light::intensity() const -> float
  {
    return m_intensity;
  }

  auto Light::setIntensity( float intensity ) -> void
  {
    if ( !std::isfinite( intensity ) || intensity < 0.0F )
      throw std::invalid_argument( "Light intensity must be finite and non-negative" );

    m_intensity = intensity;
  }

  auto Light::openingAngle() const -> float
  {
    return m_openingAngle;
  }

  auto Light::setOpeningAngle( float angle ) -> void
  {
    if ( !std::isfinite( angle ) || angle < 0.0F || angle > std::numbers::pi_v< float > )
      throw std::invalid_argument( "Light opening angle must be between zero and pi" );

    m_openingAngle = angle;
  }

  auto Light::considersLightBlocking() const -> bool
  {
    return m_considersLightBlocking;
  }

  auto Light::setConsidersLightBlocking( bool enabled ) -> void
  {
    m_considersLightBlocking = enabled;
  }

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

    if ( m_radius != radius )
    {
      m_radius = radius;
      updateLevelRegistry();
    }
  }

  auto Light::update( double ) -> void
  {
    // TODO: Update dynamic light behavior when needed, independently of
    // shading.
    updateDebugBox();
  }

  auto Light::updateDebugBox() -> void
  {
    m_debugBox.setPosition( position() );
    m_debugBox.setRotation( rotation() );
    m_debugBox.setDimensions( dimensions() );
    m_debugBox.setColor( m_color );
  }

  auto Light::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushLight( this );

    // TODO: Keep the light's box only as optional debug visualization.
    renderer.pushBox( &m_debugBox );
  }
}  // namespace engine::game
