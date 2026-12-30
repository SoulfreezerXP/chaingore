#include "engine/game_ext/camera.h"

#include <cmath>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/trigonometric.hpp>
#include <stdexcept>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/scene_renderer.h"

namespace engine::game_ext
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

  Camera::Camera( TransformState transform, Projection projection, float zoom )
      : Entity{ EntityState{ .m_transform = transform } },
        m_squareProjection{ squareProjection( projection, zoom ) }
  {
  }

  auto Camera::draw( SceneRenderer& renderer, const RenderStates& states ) const
      -> void
  {
    renderer.submitCamera( m_squareProjection, states );
  }
}  // namespace engine::game_ext
