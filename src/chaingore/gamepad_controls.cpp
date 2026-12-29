#include "chaingore/gamepad_controls.h"

#include <algorithm>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/geometric.hpp>

#include "engine/game/event.h"

namespace chaingore
{
  namespace
  {
    auto stick( glm::vec2 raw ) -> glm::vec2
    {
      // Radial dead zone preserves direction and caps diagonal speed.
      constexpr float deadZone = .18F;
      const float length = glm::length( raw );
      if ( length <= deadZone )
        return {};
      return raw / length *
             std::min( 1.F, ( length - deadZone ) / ( 1.F - deadZone ) );
    }
  }  // namespace

  auto GamepadControls::suspend() -> void
  {
    // Each held control rearms independently. A held stick must not
    // prevent the player from closing the inventory with a fresh press.
    m_blockedButtons |= m_current.m_buttons;
    m_blockLeftStick = m_blockLeftStick || m_current.m_leftStick != glm::vec2{};
    m_blockRightStick = m_blockRightStick || m_current.m_rightStick != glm::vec2{};
    m_current = { .m_connected = connected() };
    m_stickSprint = false;
    m_flickHeld = false;
    m_flick = {};
  }

  auto GamepadControls::update( const engine::game::GamepadState& pad ) -> void
  {
    m_previous = m_current;
    m_current = pad;
    // Start near the front of the trigger travel. Use a separate release
    // point so pressure wobble cannot fire a second attack.
    const auto trigger = [ this ]( Button button, float travel ) -> void
    {
      const auto i = static_cast< std::size_t >( button );
      if ( travel > 0.F )
        m_current.m_buttons[ i ] =
            travel >= ( m_previous.m_buttons[ i ] || m_blockedButtons[ i ]
                            ? .10F : .22F );
    };
    trigger( Button::LeftTrigger, pad.m_leftTrigger );
    trigger( Button::RightTrigger, pad.m_rightTrigger );
    m_current.m_leftStick = stick( pad.m_leftStick );
    m_current.m_rightStick = stick( pad.m_rightStick );
    m_blockedButtons &= m_current.m_buttons;
    m_current.m_buttons &= ~m_blockedButtons;
    m_blockLeftStick = m_blockLeftStick && m_current.m_leftStick != glm::vec2{};
    m_blockRightStick = m_blockRightStick && m_current.m_rightStick != glm::vec2{};
    if ( m_blockLeftStick )
      m_current.m_leftStick = {};
    if ( m_blockRightStick )
      m_current.m_rightStick = {};
    // L3 latches for one forward push. Also accept the click just before
    // the stick leaves its dead zone, provided the button is still down.
    constexpr float forward = -.12F;
    if ( !connected() || m_current.m_leftStick.y >= forward )
      m_stickSprint = false;
    else if ( pressed( Button::LeftStick ) )
      m_stickSprint = !m_stickSprint;
    else if ( m_previous.m_leftStick.y >= forward && held( Button::LeftStick ) )
      m_stickSprint = true;
    m_flick = {};
    const float magnitude = glm::length( m_current.m_rightStick );
    if ( !m_flickHeld && magnitude >= .65F )
    {
      m_flick = m_current.m_rightStick / magnitude;
      m_flickHeld = true;
    }
    else if ( magnitude < .28F )
      m_flickHeld = false;
  }

  auto GamepadControls::look( float dt ) const -> glm::vec2
  {
    const auto aim = m_current.m_rightStick;
    // Radians per second at full travel, finer control around the centre.
    return aim * ( .35F + .65F * glm::length( aim ) ) * glm::vec2{ 3.2F, 2.F } *
           dt;
  }
}  // namespace chaingore
