#pragma once

#include <cstddef>
#include <glm/ext/vector_float2.hpp>

#include "engine/game/event.h"

namespace chaingore
{
  // One update per changed controller snapshot. Edges are consumed in the
  // event loop. Held controls and stick positions persist across game ticks.
  class GamepadControls
  {
  public:
    using Button = engine::game::GamepadState::Button;
    auto update( const engine::game::GamepadState& pad ) -> void;
    auto suspend() -> void;
    [[nodiscard]] auto connected() const -> bool
    {
      return m_current.m_connected;
    }
    [[nodiscard]] auto held( Button button ) const -> bool
    {
      return m_current.m_buttons[ static_cast< std::size_t >( button ) ];
    }
    [[nodiscard]] auto pressed( Button button ) const -> bool
    {
      return held( button ) &&
             !m_previous.m_buttons[ static_cast< std::size_t >( button ) ];
    }
    [[nodiscard]] auto released( Button button ) const -> bool
    {
      return !held( button ) &&
             m_previous.m_buttons[ static_cast< std::size_t >( button ) ];
    }
    [[nodiscard]] auto anyPressed() const -> bool
    {
      return ( m_current.m_buttons & ~m_previous.m_buttons ).any();
    }
    [[nodiscard]] auto movement() const -> glm::vec2
    {
      return { m_current.m_leftStick.x, -m_current.m_leftStick.y };
    }
    [[nodiscard]] auto stickSprint() const -> bool
    {
      return m_stickSprint;
    }
    [[nodiscard]] auto look( float dt ) const -> glm::vec2;
    [[nodiscard]] auto flick() const -> glm::vec2
    {
      return m_flick;
    }

  private:
    engine::game::GamepadState m_current{};
    engine::game::GamepadState m_previous{};
    glm::vec2 m_flick{};
    bool m_flickHeld{};
    bool m_stickSprint{};
    decltype( m_current.m_buttons ) m_blockedButtons{};
    bool m_blockLeftStick{};
    bool m_blockRightStick{};
  };
}  // namespace chaingore
