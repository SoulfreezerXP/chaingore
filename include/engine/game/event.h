#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <optional>

namespace engine::game
{
  enum class Key : std::uint8_t
  {
    Escape,
    Left,
    Right,
    Up,
    Down,
    A,
    D,
    W,
    S,
    Space,
    Q,
    E,
    R,
    B,
    N,
    V,
    K,
    G,
    T,
    ReleaseAll,
    H,
    ShiftLeft,
    ShiftRight,
    MouseLeft,
    M,
    I,
    Enter,
    MouseMiddle,
    F1,
    F5,
    F6,
    F7,
    F8,
    Other,
    MouseRight
  };

  enum class KeyAction : std::uint8_t
  {
    Released,
    Pressed
  };

  enum class MouseMode : std::uint8_t
  {
    Absolute,
    Relative
  };

  enum class EventType : std::uint8_t
  {
    Keyboard,
    MouseMotion,
    MouseButton,
    Gamepad
  };

  // Physical positions in the standard Gamepad layout. Both sticks use
  // [-1, 1], with positive X to the right and positive Y down.
  struct GamepadState
  {
    enum class Button : std::uint8_t
    {
      South,
      East,
      West,
      North,
      LeftShoulder,
      RightShoulder,
      LeftTrigger,
      RightTrigger,
      Select,
      Start,
      LeftStick,
      RightStick,
      Up,
      Down,
      Left,
      Right,
      Home,
      Count
    };

    bool m_connected{};
    glm::vec2 m_leftStick{};
    glm::vec2 m_rightStick{};
    // Travel from released (0) to fully depressed (1).
    float m_leftTrigger{};
    float m_rightTrigger{};
    std::bitset< static_cast< std::size_t >( Button::Count ) > m_buttons{};

    friend auto operator==( const GamepadState&, const GamepadState& )
        -> bool = default;
  };

  struct Event
  {
    EventType m_type{ EventType::Keyboard };
    Key m_key{};
    KeyAction m_action{ KeyAction::Released };
    // Absolute mouse events carry logical viewport coordinates, origin top
    // left. Relative events carry only movement since the previous mouse event.
    std::optional< glm::vec2 > m_pointerPosition{};
    int m_deltaX{};
    int m_deltaY{};
    // A changed snapshot of the first standard controller, including
    // connection and disconnection. No game-specific bindings here.
    GamepadState m_gamepad{};
    // Platform clock in milliseconds. Gamepads report a sample time.
    double m_timestampMs{};
    // Relative to the start of the tick that receives the event. During
    // catch-up this can fall outside the tick, so keep the signed value.
    double m_tickOffsetMs{};
  };
}  // namespace engine::game
