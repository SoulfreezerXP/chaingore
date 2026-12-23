#include "engine/game/camera.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <limits>
#include <memory>
#include <stdexcept>

#include "engine/game/entity.h"
#include "engine/game/render_submission_interface.h"

namespace engine::game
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

  Camera::Camera()
  {
    setUpdatePolicy( UpdatePolicy::Always );
  }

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
         !std::isfinite( offset.z ) || offset == glm::vec3{ 0.0F } )
      throw std::invalid_argument( "Follow offset must be finite and nonzero" );

    m_followOffset = offset;
    m_followTarget = &target;
    setPosition( target.position() + offset );

    // Keep the entity's debug orientation consistent with the optical view.
    const auto direction = -offset;

    setRotation( {
        std::atan2( -direction.y, std::hypot( direction.x, direction.z ) ),
        offset.x == 0.0F && offset.z == 0.0F
            ? 0.0F
            : std::atan2( direction.x, direction.z ),
        0.0F } );
  }

  auto Camera::stopFollowing() -> void
  {
    m_followTarget = nullptr;
  }

  auto Camera::viewMatrix() const -> glm::mat4
  {
    if ( m_snapshotView )
      return *m_snapshotView;

    const auto eye = position();

    if ( m_followTarget )
    {
      // World up is Y. For a vertical view use Z to avoid parallel vectors.
      const glm::vec3 up =
          m_followOffset.x == 0.0F && m_followOffset.z == 0.0F
              ? glm::vec3{ 0.0F, 0.0F, std::copysign( 1.0F, m_followOffset.y ) }
              : glm::vec3{ 0.0F, 1.0F, 0.0F };

      return glm::lookAtRH( eye, m_followTarget->position(), up );
    }

    const auto orientation = cameraRotation( rotation() );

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
    const auto view = viewMatrix();
    const glm::vec3 right{ view[ 0 ][ 0 ], view[ 1 ][ 0 ], view[ 2 ][ 0 ] };
    const glm::vec3 up{ view[ 0 ][ 1 ], view[ 1 ][ 1 ], view[ 2 ][ 1 ] };

    // Invert the projected XZ basis. At the view center, perspective and
    // orthographic projection differ only by a uniform screen scale.
    const auto determinant = right.x * up.z - right.z * up.x;
    glm::vec2 ground{};

    if ( std::abs( determinant ) > std::numeric_limits< float >::epsilon() )
    {
      ground = { ( up.z * direction.x - right.z * direction.y ) / determinant,
                 ( right.x * direction.y - up.x * direction.x ) / determinant };
    }
    else
    {
      // A horizontal view cannot project forward motion onto screen Y.
      const glm::vec3 forward{ -view[ 0 ][ 2 ], -view[ 1 ][ 2 ],
                               -view[ 2 ][ 2 ] };
      ground = { right.x * direction.x + forward.x * direction.y,
                 right.z * direction.x + forward.z * direction.y };
    }

    const auto length = glm::length( ground );

    if ( length > 0.0F )
      return glm::vec2{ ground.x, -ground.y } / length *
             std::min( glm::length( direction ), 1.0F );

    return {};
  }

  auto Camera::oldState() const -> const Camera*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto Camera::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< Camera >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
    m_oldState->m_projection = m_projection;
    m_oldState->m_zoom = m_zoom;
    m_oldState->m_snapshotView = viewMatrix();

    updateDebugBox();
    m_debugBox.saveOldState();
  }

  auto Camera::update( double ) -> void
  {
    if ( m_followTarget )
      setPosition( m_followTarget->position() + m_followOffset );

    updateDebugBox();
  }

  auto Camera::updateDebugBox() -> void
  {
    m_debugBox.setPosition( position() );
    m_debugBox.setRotation( rotation() );
    m_debugBox.setDimensions( dimensions() );
    m_debugBox.setColor( glm::vec3{ 1.0F } );
  }

  auto Camera::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushBox( &m_debugBox );
    renderer.pushCamera( this );
  }
}  // namespace engine::game
