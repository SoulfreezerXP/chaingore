#include "player_controls.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <numeric>

#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"

namespace chaingore
{
  namespace
  {
    using engine::game::GamepadState;
    using Button = GamepadState::Button;
    constexpr float sprintDelay = .22F;
    constexpr double rightStickReleaseMs = 40.;
    constexpr float pi = std::numbers::pi_v< float >;

    auto stick( glm::vec2 value ) -> glm::vec2
    {
      const auto length = glm::length( value );
      if ( length <= .18F )
        return {};
      return value * ( std::min( 1.F, ( length - .18F ) / .82F ) / length );
    }
    auto held( const GamepadState& state, Button button ) -> bool
    {
      return state.m_connected &&
             state.m_buttons.test( static_cast< std::size_t >( button ) );
    }
  }  // namespace

  auto PlayerControls::reset( bool usePad, const GamepadState& state ) -> void
  {
    *this = {};
    m_usePad = usePad;
    PlayerInput ignored;
    pad( state, 0., ignored );
    suspend();
  }

  auto PlayerControls::suspend() -> void
  {
    // Each held control rearms separately after focus loss.
    m_blocked |= m_pad.m_buttons;
    m_blockMove |= m_pad.m_leftStick != glm::vec2{};
    m_blockLook |= m_pad.m_rightStick != glm::vec2{};
    m_pad = { .m_connected = m_pad.m_connected };
    m_rightStickReadyMs = 0.;
    m_latch = m_flick = m_dodge = m_run = m_walk = false;
    m_left = m_right = m_forward = m_back = false;
    m_guard = m_light = m_heavy = m_shiftL = m_shiftR = false;
    m_arrows = m_tapDirection = m_flickTravel = {};
    m_history = {};
    m_held = m_settle = 0.F;
  }

  auto PlayerControls::movement() const -> glm::vec2
  {
    if ( m_freeTurn )
      return { m_pad.m_leftStick.x, -m_pad.m_leftStick.y };
    const glm::vec2 keys{ m_right - m_left, m_forward - m_back };
    const auto move = glm::clamp( keys + m_arrows, -1.F, 1.F );
    return move / std::max( 1.F, glm::length( move ) );
  }

  auto PlayerControls::dodge( bool down, PlayerInput& input ) -> void
  {
    if ( down )
    {
      input.m_clearDodge = true;
      m_tapDirection = movement();
    }
    else if ( m_dodge && m_held < sprintDelay )
    {
      input.m_dodge = input.m_clearAttack = true;
      input.m_attack = Cut::None;
      if ( movement() != glm::vec2{} )
        m_tapDirection = movement();
      if ( m_freeTurn && m_tapDirection != glm::vec2{} )
        m_tapDirection = glm::normalize( m_tapDirection );
      input.m_movement = m_tapDirection;
    }
    m_held = 0.F;
    m_dodge = down;
  }

  auto PlayerControls::pad( const GamepadState& state, double timestampMs,
                            PlayerInput& input ) -> void
  {
    if ( !m_usePad )
      return;
    const auto previous = m_pad;
    m_pad = state;
    if ( !state.m_connected )
    {
      m_blockMove = m_blockLook = m_latch = m_flick = false;
      m_blocked.reset();
      m_rightStickReadyMs = 0.;
      if ( m_freeTurn )
      {
        m_freeTurn = m_dodge = false;
        m_held = 0.F;
      }
      return;
    }
    for ( auto button : { Button::LeftTrigger, Button::RightTrigger } )
    {
      const auto i = static_cast< std::size_t >( button );
      const auto pressure = button == Button::LeftTrigger
                                ? state.m_leftTrigger
                                : state.m_rightTrigger;
      if ( pressure > 0.F )
        m_pad.m_buttons[ i ] =
            pressure >=
            ( held( previous, button ) || m_blocked[ i ] ? .10F : .22F );
    }
    m_blocked &= m_pad.m_buttons;
    m_pad.m_buttons &= ~m_blocked;
    const auto axis = []( glm::vec2 raw, bool& blocked ) -> glm::vec2
    {
      const auto value = stick( raw );
      blocked &= value != glm::vec2{};
      return blocked ? glm::vec2{} : value;
    };
    const auto look = m_pad.m_rightStick =
        axis( state.m_rightStick, m_blockLook );
    const auto move = m_pad.m_leftStick =
        axis( state.m_leftStick, m_blockMove );
    m_freeTurn = true;
    const auto pressed = [ & ]( Button button ) -> bool
    {
      return held( m_pad, button ) && !held( previous, button );
    };
    input.m_anyPress |= ( m_pad.m_buttons & ~previous.m_buttons ).any();
    if ( held( previous, Button::East ) != held( m_pad, Button::East ) )
      dodge( held( m_pad, Button::East ), input );
    if ( move.y >= -.12F )
      m_latch = false;
    else if ( pressed( Button::LeftStick ) )
      m_latch = !m_latch;
    else if ( previous.m_leftStick.y >= -.12F &&
              held( m_pad, Button::LeftStick ) )
      m_latch = true;

    input.m_interact |= pressed( Button::South );
    input.m_toggleSaw |= pressed( Button::North );
    input.m_back |= pressed( Button::East );
    input.m_inventory |= pressed( Button::Start );
    input.m_map |= pressed( Button::Select );
    // R3 toggles immediately. At 60 Hz a bouncing switch can look released
    // for two frames, so rearm only after a stable release.
    if ( held( previous, Button::RightStick ) &&
         !held( m_pad, Button::RightStick ) )
      m_rightStickReadyMs = timestampMs + rightStickReleaseMs;
    if ( pressed( Button::RightStick ) && timestampMs >= m_rightStickReadyMs )
      input.m_focus = true;

    if ( !m_flick && glm::length( look ) >= .65F )
    {
      input.m_flick = glm::normalize( look );
      m_flick = true;
    }
    else if ( glm::length( look ) < .28F )
      m_flick = false;
    if ( pressed( Button::LeftShoulder ) )
    {
      input.m_clearAttack = true;
      input.m_attack = Cut::None;
    }
    if ( pressed( Button::RightTrigger ) )
      input.m_attack = Cut::Heavy;
    else if ( pressed( Button::RightShoulder ) )
      input.m_attack = Cut::Light;
  }

  auto PlayerControls::key( const engine::game::Event& event,
                            PlayerInput& input ) -> void
  {
    using enum engine::game::Key;
    const auto key = event.m_key;
    const bool down = event.m_action == engine::game::KeyAction::Pressed;
    input.m_anyPress |= down;
    if ( key == Escape )
      input.m_back |= down;
    else if ( key == H )
      input.m_toggleRoofs |= down;
    else if ( key == I )
      input.m_inventory |= down;
    else if ( key == M || ( m_freeTurn && key == MouseLeft ) )
      input.m_map |= down;
    else if ( down && key == G )
      m_view = View::Close;
    else if ( down && key == B )
      m_view = View::Perspective;
    else if ( down && key == N )
      m_view = View::Isometric;
    else if ( down && key == T )
      m_view = View::Telephoto;
    else if ( m_freeTurn )
      return;
    else if ( key == W )
      m_forward = down;
    else if ( key == S )
      m_back = down;
    else if ( key == A )
      m_left = down;
    else if ( key == D )
      m_right = down;
    else if ( key == Left || key == Right )
      m_arrows.x = !down ? 0.F : key == Left ? -1.F : 1.F;
    else if ( key == Up || key == Down )
      m_arrows.y = !down ? 0.F : key == Down ? -1.F : 1.F;
    else if ( key == R )
      m_run = down;
    else if ( key == V )
      m_walk = down;
    else if ( key == Space )
      dodge( down, input );
    else if ( key == ShiftLeft )
      m_shiftL = down;
    else if ( key == ShiftRight )
      m_shiftR = down;
    else if ( key == MouseRight )
    {
      m_guard = down;
      if ( down )
      {
        input.m_clearAttack = true;
        input.m_attack = Cut::None;
      }
    }
    else if ( key == MouseLeft )
    {
      m_heavy = down && ( m_shiftL || m_shiftR );
      m_light = down && !m_heavy;
      if ( down )
        input.m_attack = m_heavy ? Cut::Heavy : Cut::Light;
    }
    else if ( key == E && down )
    {
      input.m_interact = input.m_toggleSaw = true;
      input.m_clearAttack = true;
      input.m_attack = Cut::None;
    }
    else if ( key == MouseMiddle && down )
      input.m_focus = true;
  }

  auto PlayerControls::read( engine::game::EventReaderInterface& events,
                             double deltaTime, bool cameraActive,
                             float heading ) -> PlayerInput
  {
    using engine::game::EventType;
    const auto dt = static_cast< float >( deltaTime );
    PlayerInput input;
    glm::vec2 look{};
    engine::game::Event event;
    while ( events.pop( event ) )
    {
      if ( event.m_type == EventType::Gamepad )
        pad( event.m_gamepad, event.m_timestampMs, input );
      else if ( event.m_type == EventType::MouseMotion )
      {
        if ( cameraActive && !m_freeTurn && !event.m_pointerPosition )
          look += glm::vec2{ event.m_deltaX, event.m_deltaY };
      }
      else if ( event.m_key == engine::game::Key::ReleaseAll )
      {
        suspend();
        input = {};
        input.m_clearAttack = input.m_clearDodge = true;
        look = {};
      }
      else
      {
        const auto previous = m_view;
        key( event, input );
        if ( previous != m_view )
        {
          if ( previous == View::Close )
            m_orbit = m_overview;
          if ( m_view == View::Close )
          {
            m_overview = m_orbit;
            m_orbit = { heading, .23F };
          }
          if ( m_view == View::Isometric )
            m_orbit = { pi * .25F, PlayerInput{}.m_pitch };
          if ( m_view == View::Close || m_view == View::Isometric )
          {
            look = {};
            m_history = {};
          }
        }
      }
      if ( m_dodge && movement() != glm::vec2{} )
        m_tapDirection = movement();
    }
    if ( !cameraActive )
    {
      look = m_flickTravel = input.m_flick = {};
      m_settle = 0.F;
      m_history = {};
    }
    else if ( m_freeTurn )
    {
      const auto aim = m_pad.m_rightStick;
      look = aim * ( .35F + .65F * glm::length( aim ) ) *
             glm::vec2{ 3.2F, 2.F } * dt;
    }
    else
    {
      if ( m_settle > 0.F )
        m_settle = glm::length( look ) > 3.F ? .12F : m_settle - dt;
      else
      {
        m_flickTravel = m_flickTravel * std::exp( -10.F * dt ) + look;
        if ( glm::length( m_flickTravel ) >= 82.F )
        {
          input.m_flick = glm::normalize( m_flickTravel );
          m_settle = .12F;
          m_flickTravel = {};
        }
      }
      // Share a burst of mouse events over five ticks without losing travel.
      std::ranges::rotate( m_history, m_history.end() - 1 );
      m_history.front() = look;
      look =
          std::accumulate( m_history.begin(), m_history.end(), glm::vec2{} ) *
          ( .001F / static_cast< float >( m_history.size() ) );
    }
    input.m_cycle = ( input.m_flick.x > 0 ) - ( input.m_flick.x < 0 );
    if ( m_view == View::Isometric || m_view == View::Telephoto )
      input.m_focus = false;
    m_orbit.x = std::remainder( m_orbit.x - look.x, 2.F * pi );
    const bool close = m_view == View::Close;
    const float minimum = close                         ? -.50F
                          : m_view == View::Perspective ? -.25F
                                                        : .10F;
    m_orbit.y =
        std::clamp( m_orbit.y + look.y, minimum, close ? 1.32F : 1.42F );
    input.m_yaw = m_orbit.x;
    input.m_pitch = m_orbit.y;
    input.m_view = m_view;
    m_held = m_dodge ? std::min( sprintDelay, m_held + dt ) : 0.F;
    if ( !input.m_dodge )
      input.m_movement = movement();
    input.m_walk = m_walk;
    input.m_freeTurn = m_freeTurn;
    input.m_sprint =
        m_run || m_held >= sprintDelay || ( m_freeTurn && m_latch );
    input.m_guard = m_guard || held( m_pad, Button::LeftShoulder );
    input.m_charge = m_heavy || held( m_pad, Button::RightTrigger );
    // A held saw must not start another swing between the press and
    // release of a roll. Holding through the sprint threshold resumes it.
    const bool awaitingTap = m_dodge && m_held < sprintDelay;
    input.m_repeatLight = !awaitingTap && !input.m_guard && !input.m_charge &&
                          ( m_light || held( m_pad, Button::RightShoulder ) );
    return input;
  }
}  // namespace chaingore
