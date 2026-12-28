#pragma once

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
    Enter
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
    MouseButton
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
  };
}  // namespace engine::game
