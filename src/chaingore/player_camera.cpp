#include "player_camera.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <numbers>

#include "engine/game_ext/camera.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/trigger_message.h"
#include "player_controls.h"

namespace chaingore
{
  using namespace engine::game_ext;
  namespace
  {
    auto lens( View view ) -> Projection
    {
      if ( view == View::Isometric )
        return Projection::Orthographic;
      if ( view == View::Telephoto )
        return Projection::Telephoto;
      return Projection::Perspective;
    }
    auto orbit( glm::vec3 centre, View view, const CameraInput& input )
        -> TransformState
    {
      const bool close = view == View::Close;
      constexpr auto pi = std::numbers::pi_v< float >;
      // The three overview lenses show the same eleven metres at the player.
      float distance =
          close ? 3.65F
          : view == View::Isometric
              ? std::sqrt( 1200.F )
              : 5.5F / std::tan( ( view == View::Perspective ? 25.F : 12.5F ) *
                                 pi / 180.F );
      const auto yaw = glm::angleAxis( pi + input.m_yaw, glm::vec3{ 0, 1, 0 } );
      const auto tilt = []( float angle ) -> glm::quat
      {
        return glm::angleAxis( angle, glm::vec3{ 1, 0, 0 } );
      };
      auto pitch = input.m_pitch;
      if ( input.m_focusDistance > 0.F )
      {
        pitch = close ? .33F : .53F;
        distance = std::max( close ? 5.F : 11.8F,
                             4.7F + .75F * input.m_focusDistance +
                                 std::max( 0.F, input.m_focusHeight ) );
        centre += yaw *
                  glm::vec3{ 0, input.m_focusHeight, input.m_focusDistance } *
                  .42F;
        centre.y += .18F;
      }
      else if ( close )
        centre.y += .28F * input.m_playerHeight;
      // Near the floor the eye stops descending, but the gaze can still tilt.
      const float minY = close ? .4F : 1.5F;
      const float elevation =
          std::max( pitch, std::asin( std::clamp(
                               ( minY - centre.y ) / distance, -1.F, 1.F ) ) );
      return { .m_position = centre - yaw * tilt( elevation ) *
                                          glm::vec3{ 0, 0, distance },
               .m_rotation = yaw * tilt( pitch ) };
    }
  }  // namespace

  auto cameraEye( const CameraInput& input, glm::vec3 centre ) -> glm::vec3
  {
    return orbit( centre, input.m_view, input ).m_position;
  }

  PlayerCamera::PlayerCamera( EntityId player, glm::vec3 centre, View view,
                              const CameraInput& input )
      : Camera{ orbit( centre, view, input ), lens( view ) },
        m_player{ player },
        m_view{ view },
        m_input{ input }
  {
  }

  auto PlayerCamera::update( double, const Level& level, const EntityState&,
                             UpdateState& newState ) -> void
  {
    newState.appearance().m_visible = m_view == m_input.m_view;
    newState.setTransform( orbit(
        level.state( m_player ).m_transform.m_position, m_view, m_input ) );
  }
}  // namespace chaingore
