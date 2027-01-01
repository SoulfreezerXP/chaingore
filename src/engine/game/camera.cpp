#include "engine/game/camera.h"

#include <cmath>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <optional>
#include <stdexcept>

#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"

namespace engine::game
{
  namespace
  {
    auto squareProjection( Projection projection, float zoom ) -> glm::mat4
    {
      if ( !std::isfinite( zoom ) || zoom <= 0.F )
        throw std::invalid_argument( "Zoom must be positive and finite" );

      constexpr float nearPlane = .1F;
      constexpr float farPlane = 1000.F;
      if ( projection == Projection::Orthographic )
      {
        const float halfHeight = 5.5F / zoom;
        return glm::orthoRH_NO( -halfHeight, halfHeight, -halfHeight,
                                halfHeight, nearPlane, farPlane );
      }
      const float degrees = projection == Projection::Telephoto ? 25.F : 50.F;
      const float angle =
          2.F * std::atan( std::tan( glm::radians( degrees ) * .5F ) / zoom );
      return glm::perspectiveRH_NO( angle, 1.F, nearPlane, farPlane );
    }
  }  // namespace

  auto CameraView::orthographic( glm::vec3 eye, glm::vec3 target, glm::vec3 up,
                                 float height ) -> CameraView
  {
    CameraView view;
    view.m_eye = eye;
    view.m_view = glm::lookAtRH( eye, target, up );
    view.m_projection =
        squareProjection( Projection::Orthographic, 11.F / height );
    return view;
  }

  auto CameraView::projectionMatrix( float aspect ) const -> glm::mat4
  {
    auto result = m_projection;
    result[ 0 ][ 0 ] /= aspect;
    return result;
  }

  Camera::Camera( TransformState transform, Projection projection, float zoom )
      : Entity{ EntityState{ .m_transform = transform,
                             .m_updatePolicy = UpdatePolicy::Always } },
        m_squareProjection{ squareProjection( projection, zoom ) }
  {
  }

  auto Camera::viewProjection( const TransformState& pose, float aspect ) const
      -> glm::mat4
  {
    auto projection = m_squareProjection;
    projection[ 0 ][ 0 ] /= aspect;
    // Camera forward is +Z, while the projection looks along -Z.
    const auto turn =
        glm::quat{ 0.F, 0.F, 1.F, 0.F } * glm::conjugate( pose.m_rotation );
    return projection *
           glm::translate( glm::mat4_cast( turn ), -pose.m_position );
  }

  auto Camera::project( const TransformState& pose, glm::vec3 point,
                        float aspect ) const -> std::optional< glm::vec2 >
  {
    if ( !( aspect > 0.F ) )
      return {};
    const auto clip = viewProjection( pose, aspect ) * glm::vec4{ point, 1.F };
    if ( clip.w <= 0.F || std::abs( clip.x ) > clip.w ||
         std::abs( clip.y ) > clip.w || std::abs( clip.z ) > clip.w )
      return {};
    return glm::vec2{ .5F + .5F * clip.x / clip.w,
                      .5F - .5F * clip.y / clip.w };
  }

  auto Camera::draw( DrawInterface& renderer, const RenderStates& states ) const
      -> void
  {
    renderer.pushCamera( m_squareProjection, states );
  }
}  // namespace engine::game
