#include "chaingore/start_screen.h"

#include <algorithm>
#include <cmath>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>

#include "chaingore/gamepad_controls.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/event.h"
#include "engine/game/sprite.h"

namespace chaingore
{
  StartScreen::StartScreen( engine::game::AssetManagerInterface& assetManager )
  {
    m_backdrop.setColor( { .025F, .019F, .016F, 1 } );
    m_backdrop.setDimensions( { 1, 1, 0 } );
    m_title.setTexture( assetManager.loadTexture( "hud-title" ) );
    m_waiting.setTexture( assetManager.loadTexture( "hud-input-wait" ) );
    m_keyboardChoice.setTexture(
        assetManager.loadTexture( "hud-input-keyboard" ) );
    m_gamepadChoice.setTexture(
        assetManager.loadTexture( "hud-input-gamepad" ) );
    m_startButton.setTexture( assetManager.loadTexture( "hud-start" ) );
    m_padStartButton.setTexture( assetManager.loadTexture( "hud-start-pad" ) );
    m_settingsButton.setTexture( assetManager.loadTexture( "hud-settings" ) );
  }

  auto StartScreen::layout( glm::vec2 viewport ) -> void
  {
    if ( viewport == m_viewport )
      return;
    m_viewport = viewport;
    if ( viewport.x <= 0 || viewport.y <= 0 )
      return;

    constexpr glm::vec2 art{ 1672, 941 };
    const float scale = std::min( viewport.x / art.x, viewport.y / art.y );
    const auto offset = ( viewport - art * scale ) * .5F;
    const auto place = [ & ]( engine::game::Sprite& sprite, glm::vec2 origin,
                              glm::vec2 size ) -> void
    {
      sprite.setPosition( { ( offset + scale * origin ) / viewport, 0 } );
      sprite.setDimensions( { scale * size / viewport, 0 } );
    };
    place( m_title, {}, art );
    for ( auto* choice : { &m_waiting, &m_keyboardChoice, &m_gamepadChoice } )
      place( *choice, { 42, 563 }, { 444, 104 } );
    for ( auto* start : { &m_startButton, &m_padStartButton } )
    {
      place( *start, { 42, 670 }, { 444, 84 } );
      start->setColor( glm::vec4{ 1.F } );
    }
    place( m_settingsButton, { 42, 754 }, { 444, 84 } );
  }

  auto StartScreen::handleInput( const engine::game::Event& event,
                                 const GamepadControls& pad ) -> bool
  {
    using Button = GamepadControls::Button;
    using engine::game::EventType;
    using engine::game::Key;
    if ( event.m_type == EventType::Gamepad )
    {
      m_connected = pad.connected();
      const bool confirm =
          pad.pressed( Button::South ) || pad.pressed( Button::Start );
      const float stick = pad.movement().x;
      const bool choose = !m_stickHeld && std::abs( stick ) > .6F;
      if ( choose || std::abs( stick ) < .3F )
        m_stickHeld = choose;
      if ( !m_connected || pad.pressed( Button::Left ) || ( choose && stick < 0.F ) )
        m_gamepad = false;
      else if ( pad.pressed( Button::Right ) || choose )
        m_gamepad = true;
      else if ( confirm )
      {
        if ( m_gamepad )
          return true;
        m_gamepad = true;
      }
      return false;
    }
    const bool pressed = event.m_action == engine::game::KeyAction::Pressed;
    if ( event.m_type == EventType::Keyboard )
    {
      if ( pressed &&
           ( event.m_key == Key::Left || event.m_key == Key::Right ) )
        m_gamepad = m_connected && event.m_key == Key::Right;
      return pressed && event.m_key == Key::Enter;
    }
    if ( !event.m_pointerPosition || m_viewport.x <= 0 || m_viewport.y <= 0 )
      return false;

    // Use the press position itself, even when there was no prior hover.
    // Exclude the transparent shadow around the steel plate.
    const auto point = *event.m_pointerPosition / m_viewport;
    const bool click = event.m_type == EventType::MouseButton &&
                       event.m_key == Key::MouseLeft && pressed;
    const auto choice = ( point - glm::vec2{ m_waiting.position() } ) /
                        glm::vec2{ m_waiting.dimensions() } *
                        glm::vec2{ 444, 104 };
    if ( click && choice.y >= 36 && choice.y <= 92 )
    {
      if ( choice.x >= 10 && choice.x <= 218 )
        m_gamepad = false;
      if ( choice.x >= 226 && choice.x <= 434 && m_connected )
        m_gamepad = true;
    }
    const auto local = ( point - glm::vec2{ m_startButton.position() } ) /
                       glm::vec2{ m_startButton.dimensions() };
    const bool overStart = local.x >= .02F && local.x <= .98F &&
                           local.y >= .10F && local.y <= .89F;
    const auto tint =
        overStart ? glm::vec4{ 1.3F, 1.23F, 1.1F, 1.F } : glm::vec4{ 1.F };
    m_startButton.setColor( tint );
    m_padStartButton.setColor( tint );
    return overStart && click;
  }

  auto StartScreen::draw(
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    m_backdrop.draw( renderer );
    m_title.draw( renderer );
    const auto& input = !m_connected ? m_waiting
                        : m_gamepad  ? m_gamepadChoice
                                     : m_keyboardChoice;
    input.draw( renderer );
    ( m_gamepad ? m_padStartButton : m_startButton ).draw( renderer );
    m_settingsButton.draw( renderer );
  }
}  // namespace chaingore
