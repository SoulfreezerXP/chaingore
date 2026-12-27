#pragma once

#include <cstdint>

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
    M
  };

  enum class KeyAction : std::uint8_t
  {
    Released,
    Pressed
  };

  enum class EventType : std::uint8_t
  {
    Keyboard,
    MouseMotion,
    MouseButton
  };

  struct Event
  {
    EventType m_type{ EventType::Keyboard };
    Key m_key{};
    KeyAction m_action{ KeyAction::Released };
    // Relative pointer movement since the previous mouse event.
    int m_deltaX{};
    int m_deltaY{};
  };
}  // namespace engine::game
