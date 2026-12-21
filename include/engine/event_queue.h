#pragma once

#include <cstdint>
#include <queue>

namespace engine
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
    ReleaseAll
  };

  enum class KeyAction : std::uint8_t
  {
    Released,
    Pressed
  };

  struct Event
  {
    Key m_key{};
    KeyAction m_action{ KeyAction::Released };
  };

  class EventQueue
  {
  public:
    auto push( Event event ) -> void;
    auto pop( Event& event ) -> bool;
    // The current queue must be fully consumed before swapping.
    auto swapQueues() -> void;

  private:
    std::queue< Event > m_current;
    std::queue< Event > m_pending;
  };
}  // namespace engine
