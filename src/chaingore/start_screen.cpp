#include "start_screen.h"

#include <algorithm>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/render_submission_interface.h"

namespace chaingore
{
  using namespace engine::game;

  StartScreen::StartScreen( AssetManagerInterface& assets )
  {
    m_art.setTexture( assets.loadTexture( "hud-title" ) );
    m_keyboard.setTexture( assets.loadTexture( "hud-input-keyboard" ) );
    m_controller.setTexture( assets.loadTexture( "hud-input-gamepad" ) );
    m_disconnected.setTexture( assets.loadTexture( "hud-input-wait" ) );
    m_start.setTexture( assets.loadTexture( "hud-start" ) );
    m_padStart.setTexture( assets.loadTexture( "hud-start-pad" ) );
    m_loading.setTexture( assets.loadTexture( "hud-loading" ) );
  }

  auto StartScreen::layout( glm::vec2 viewport ) -> void
  {
    if ( viewport.x <= 0 || viewport.y <= 0 )
      return;
    m_area = viewport;
    const glm::vec2 artwork{ 1672, 941 };
    const auto scale =
        std::min( viewport.x / artwork.x, viewport.y / artwork.y );
    const auto origin = ( viewport - artwork * scale ) * .5F;
    const auto place = [ & ]( Sprite& sprite, glm::vec2 position,
                              glm::vec2 size ) -> void
    {
      sprite.setPosition( { ( origin + position * scale ) / viewport, 0 } );
      sprite.setDimensions( { size * scale / viewport, 0 } );
    };
    place( m_art, {}, artwork );
    for ( auto* choice : { &m_keyboard, &m_controller, &m_disconnected } )
      place( *choice, { 52, 573 }, { 444, 104 } );
    for ( auto* start : { &m_start, &m_padStart } )
      place( *start, { 52, 687 }, { 444, 84 } );
    place( m_loading, { 52, 675 }, { 616, 70 } );
  }

  auto StartScreen::button( const GamepadState& pad ) -> bool
  {
    using Button = GamepadState::Button;
    const auto down = pad.m_buttons & ~m_pad.m_buttons;
    const bool confirm =
        down.test( static_cast< std::size_t >( Button::South ) ) && m_usePad;
    if ( !pad.m_connected ||
         down.test( static_cast< std::size_t >( Button::Left ) ) )
      m_usePad = false;
    else if ( down.any() )
      m_usePad = true;
    m_pad = pad;
    return confirm;
  }

  auto StartScreen::pointer( glm::vec2 position, bool clicked ) -> bool
  {
    if ( m_area.x <= 0 || m_area.y <= 0 )
      return false;
    const auto local = [ & ]( const Sprite& control ) -> glm::vec2
    {
      return ( position / m_area - glm::vec2{ control.position() } ) /
             glm::vec2{ control.dimensions() };
    };
    const auto inside = []( glm::vec2 p ) -> bool
    {
      return p.x >= 0 && p.x <= 1 && p.y >= 0 && p.y <= 1;
    };
    const auto choice = local( m_keyboard );
    if ( clicked && inside( choice ) && choice.y > .3F )
      m_usePad = choice.x >= .5F && m_pad.m_connected;
    const bool over = inside( local( m_start ) );
    for ( auto* button : { &m_start, &m_padStart } )
      button->setColor( over ? glm::vec4{ 1, .88F, .63F, 1 } : glm::vec4{ 1 } );
    return clicked && over;
  }

  auto StartScreen::read( EventReaderInterface& events ) -> bool
  {
    Event event;
    bool start = false;
    while ( events.pop( event ) )
    {
      if ( event.m_type == EventType::Gamepad )
        start |= button( event.m_gamepad );
      else if ( event.m_pointerPosition )
        start |= pointer( *event.m_pointerPosition,
                          event.m_key == Key::MouseLeft &&
                              event.m_action == KeyAction::Pressed );
      else if ( event.m_action == KeyAction::Pressed )
      {
        if ( event.m_key == Key::Left || event.m_key == Key::Right )
          m_usePad = m_pad.m_connected && event.m_key == Key::Right;
        if ( event.m_key == Key::Enter )
          start = true;
      }
    }
    return start;
  }

  auto StartScreen::draw( RenderSubmissionInterface& renderer,
                          bool loading ) const -> void
  {
    renderer.pushSprite( &m_art );
    if ( loading )
      renderer.pushSprite( &m_loading );
    else
    {
      renderer.pushSprite( !m_pad.m_connected ? &m_disconnected
                           : m_usePad         ? &m_controller
                                              : &m_keyboard );
      renderer.pushSprite( m_usePad ? &m_padStart : &m_start );
    }
  }
}  // namespace chaingore
