#pragma once
#include <glm/ext/vector_float3.hpp>

#include "engine/game/camera.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"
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

  class PlayerCamera final : public engine::game::Camera
  {
  public:
    PlayerCamera( engine::game::EntityId player, glm::vec3 centre, View view,
                  const CameraInput& input );

  protected:
    auto update( double, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;

  private:
    const engine::game::EntityId m_player;
    const View m_view;
    const CameraInput& m_input;
  };
}  // namespace chaingore
