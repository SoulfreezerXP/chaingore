#pragma once

#include <glm/ext/vector_float2.hpp>

namespace engine::game
{
  struct GamepadState;
  class EventReaderInterface;
}  // namespace engine::game

namespace chaingore
{
  // Both the camera and player read the same input for the whole tick.
  struct PlayerInput
  {
    glm::vec2 m_movement{};  // Right and forward, relative to the camera.
    float m_yaw{};
    float m_pitch{ .49F };
    bool m_freeTurn{};
    bool m_walk{};
    bool m_sprint{};
  };

  class PlayerControls
  {
  public:
    [[nodiscard]] auto read( engine::game::EventReaderInterface& events,
                             double deltaTime ) -> PlayerInput;

  private:
    float m_yaw{};
    float m_pitch{ PlayerInput{}.m_pitch };
    bool m_freeTurn{};
    struct Keys
    {
      bool m_left{}, m_right{}, m_forward{}, m_back{};
      bool m_walk{}, m_sprint{};
    } m_keys;
    glm::vec2 m_leftStick{};
    glm::vec2 m_rightStick{};
    bool m_circle{};
    bool m_stickPressed{};
    bool m_stickSprint{};
    float m_sprintHeld{};

    auto readPad( const engine::game::GamepadState& pad ) -> void;
  };
}  // namespace chaingore
