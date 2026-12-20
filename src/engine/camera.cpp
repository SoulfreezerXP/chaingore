#include "engine/camera.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <stdexcept>

#include "engine/entity.h"
#include "engine/renderer.h"

namespace engine
{
  namespace
  {
    auto cameraRotation( glm::vec3 rotation ) -> glm::mat4
    {
      auto matrix = glm::rotate( glm::mat4{ 1.0F }, rotation.y,
                                 glm::vec3{ 0.0F, 1.0F, 0.0F } );
      matrix = glm::rotate( matrix, rotation.x, glm::vec3{ 1.0F, 0.0F, 0.0F } );
      return glm::rotate( matrix, rotation.z, glm::vec3{ 0.0F, 0.0F, 1.0F } );
    }
  }  // namespace

  auto Camera::setProjection( Projection projection ) -> void
  {
    m_projection = projection;
  }

  auto Camera::zoom( float factor ) -> void
  {
    if ( !std::isfinite( factor ) || factor <= 0.0F )
      throw std::invalid_argument( "Zoom must be positive and finite" );

    m_zoom = factor;
  }

  auto Camera::follow( const Entity& target, glm::vec3 offset ) -> void
  {
    if ( &target == this )
      throw std::invalid_argument( "A camera cannot follow itself" );

    if ( !std::isfinite( offset.x ) || !std::isfinite( offset.y ) ||
         !std::isfinite( offset.z ) )
      throw std::invalid_argument( "Follow offset must be finite" );

    m_followOffset = offset;
    m_followTarget = &target;
    setPosition( target.position() + offset );
  }

  auto Camera::stopFollowing() -> void
  {
    m_followTarget = nullptr;
  }

  auto Camera::viewMatrix() const -> glm::mat4
  {
    const auto orientation = cameraRotation( rotation() );
    const auto eye = position();
    return glm::lookAtRH( eye, eye + glm::vec3{ orientation[ 2 ] },
                          glm::vec3{ orientation[ 1 ] } );
  }

  auto Camera::projectionMatrix( float aspectRatio ) const -> glm::mat4
  {
    if ( !std::isfinite( aspectRatio ) || aspectRatio <= 0.0F )
      throw std::invalid_argument( "Aspect ratio must be positive and finite" );

    constexpr float nearPlane = 0.1F;
    constexpr float farPlane = 1000.0F;

    if ( m_projection == Projection::Orthographic )
    {
      constexpr float orthographicHeight = 16.0F;
      const auto halfHeight = orthographicHeight * 0.5F / m_zoom;
      const auto halfWidth = halfHeight * aspectRatio;
      return glm::orthoRH_NO( -halfWidth, halfWidth, -halfHeight, halfHeight,
                             nearPlane, farPlane );
    }

    const auto baseFieldOfView = glm::radians(
        m_projection == Projection::Telephoto ? 25.0F : 50.0F );
    const auto fieldOfView =
        2.0F * std::atan( std::tan( baseFieldOfView * 0.5F ) / m_zoom );
    return glm::perspectiveRH_NO( fieldOfView, aspectRatio, nearPlane,
                                  farPlane );
  }

  auto Camera::screenToGroundDirection( glm::vec2 direction ) const -> glm::vec2
  {
    const auto orientation = cameraRotation( rotation() );
    const glm::vec3 right = -glm::vec3{ orientation[ 0 ] };
    const glm::vec3 up{ orientation[ 1 ] };

    // Invert the projected XZ basis. At the view center, perspective and
    // orthographic projection differ only by a uniform screen scale.
    const auto determinant = right.x * up.z - right.z * up.x;
    glm::vec2 ground{};

    if ( std::abs( determinant ) > 0.000001F )
    {
      ground = { ( up.z * direction.x - right.z * direction.y ) / determinant,
                 ( right.x * direction.y - up.x * direction.x ) / determinant };
    }
    else
    {
      // A horizontal view cannot project forward motion onto screen Y.
      const glm::vec3 forward{ orientation[ 2 ] };
      ground = { right.x * direction.x + forward.x * direction.y,
                 right.z * direction.x + forward.z * direction.y };
    }

    const auto length = glm::length( ground );
    if ( length > 0.0F )
      return glm::vec2{ ground.x, -ground.y } / length *
             std::min( glm::length( direction ), 1.0F );

    return {};
  }

  auto Camera::update( double ) -> void
  {
    if ( m_followTarget != nullptr )
      setPosition( m_followTarget->position() + m_followOffset );
  }

  auto Camera::draw( Renderer& renderer ) const -> void
  {
    // TODO: Replace the placeholder box with optional debug visualization.
    renderer.pushBox( position(), rotation(), dimensions(), glm::vec3{ 1.0F } );
  }
}  // namespace engine
