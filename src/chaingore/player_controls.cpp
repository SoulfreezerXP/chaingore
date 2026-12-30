#include "player_controls.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/geometric.hpp>
#include <numbers>

#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"

namespace chaingore
{
  namespace
  {
    auto stick( glm::vec2 raw ) -> glm::vec2
    {
      constexpr float deadZone = .18F;
      const float length = glm::length( raw );
      if ( length <= deadZone )
        return {};
      return raw / length *
             std::min( 1.F, ( length - deadZone ) / ( 1.F - deadZone ) );
    }
  }  // namespace

  auto PlayerControls::readPad( const engine::game::GamepadState& pad ) -> void
  {
    using Button = engine::game::GamepadState::Button;
    const auto held = [ &pad ]( Button button ) -> bool
    {
      return pad.m_connected &&
             pad.m_buttons[ static_cast< std::size_t >( button ) ];
    };

    constexpr float forward = -.12F;
    const bool wasForward = m_leftStick.y < forward;
    m_leftStick = pad.m_connected ? stick( pad.m_leftStick ) : glm::vec2{};
    m_rightStick = pad.m_connected ? stick( pad.m_rightStick ) : glm::vec2{};
    m_circle = held( Button::East );
    const bool click = held( Button::LeftStick );
    if ( m_leftStick.y >= forward )
      m_stickSprint = false;
    else if ( click && !m_stickPressed )
      m_stickSprint = !m_stickSprint;
    else if ( click && !wasForward )
      m_stickSprint = true;
    m_stickPressed = click;

    if ( !pad.m_connected )
      m_freeTurn = false;
    else if ( m_leftStick != glm::vec2{} || m_rightStick != glm::vec2{} )
      m_freeTurn = true;
  }

  auto PlayerControls::read( engine::game::EventReaderInterface& events,
                             double deltaTime ) -> PlayerInput
  {
    using engine::game::EventType;
    using engine::game::Key;
    const auto dt = static_cast< float >( deltaTime );
    glm::vec2 look{};
    engine::game::Event event;
    while ( events.pop( event ) )
    {
      if ( event.m_type == EventType::Gamepad )
        readPad( event.m_gamepad );
      else if ( event.m_type == EventType::MouseMotion )
      {
        look += glm::vec2{ event.m_deltaX, event.m_deltaY } * .001F;
        m_freeTurn = false;
      }
      else if ( event.m_key == Key::ReleaseAll )
      {
        m_keys = {};
        readPad( {} );
        m_sprintHeld = 0.F;
        look = {};
      }
      else if ( event.m_type == EventType::Keyboard )
      {
        const bool down = event.m_action == engine::game::KeyAction::Pressed;
        if ( event.m_key == Key::W )
          m_keys.m_forward = down;
        else if ( event.m_key == Key::S )
          m_keys.m_back = down;
        else if ( event.m_key == Key::A )
          m_keys.m_left = down;
        else if ( event.m_key == Key::D )
          m_keys.m_right = down;
        else if ( event.m_key == Key::V )
          m_keys.m_walk = down;
        else if ( event.m_key == Key::Space )
          m_keys.m_sprint = down;
        else
          continue;
        if ( down )
          m_freeTurn = false;
      }
    }

    const glm::vec2 keyboard{ m_keys.m_right - m_keys.m_left,
                              m_keys.m_forward - m_keys.m_back };
    if ( keyboard != glm::vec2{} )
      m_freeTurn = false;
    glm::vec2 movement{};
    if ( m_freeTurn )
    {
      movement = { m_leftStick.x, -m_leftStick.y };
      look = m_rightStick * ( .35F + .65F * glm::length( m_rightStick ) ) *
             glm::vec2{ 3.2F, 2.F } * dt;
    }
    else
      movement = keyboard / std::max( 1.F, glm::length( keyboard ) );

    m_yaw = std::remainder( m_yaw - look.x, 2.F * std::numbers::pi_v< float > );
    m_pitch = std::clamp( m_pitch + look.y, .04F, 1.32F );
    constexpr float sprintHold = .22F;
    const bool held = m_freeTurn ? m_circle : m_keys.m_sprint;
    m_sprintHeld = held ? std::min( sprintHold, m_sprintHeld + dt ) : 0.F;
    return { .m_movement = movement,
             .m_yaw = m_yaw,
             .m_pitch = m_pitch,
             .m_freeTurn = m_freeTurn,
             .m_walk = m_keys.m_walk,
             .m_sprint = m_sprintHeld >= sprintHold ||
                         ( m_freeTurn && m_stickSprint ) };
  }
}  // namespace chaingore
