#pragma once
#include <glm/ext/vector_float3.hpp>

#include "engine/game_ext/camera.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"
#include "player_controls.h"

namespace chaingore
{
  struct CameraInput
  {
    View m_view{ View::Perspective };
    float m_yaw{}, m_pitch{ PlayerInput{}.m_pitch };
    float m_playerHeight{};
    float m_focusDistance{}, m_focusHeight{};
    bool m_fadeRoofs{ true };
  };

  [[nodiscard]] auto cameraEye( const CameraInput& input, glm::vec3 centre )
      -> glm::vec3;

  class PlayerCamera final : public engine::game_ext::Camera
  {
  public:
    PlayerCamera( engine::game_ext::EntityId player, glm::vec3 centre,
                  View view, const CameraInput& input );

  protected:
    auto update( double, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;

  private:
    const engine::game_ext::EntityId m_player;
    const View m_view;
    const CameraInput& m_input;
  };
}  // namespace chaingore
