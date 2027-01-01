#include "start_screen.h"

#include <algorithm>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <string_view>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/draw_interface.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "level_loader.h"

namespace chaingore
{
  using namespace engine::game;

  StartScreen::StartScreen( AssetManagerInterface& assets,
                            std::string_view preferredFolder )
      : m_levels{ availableLevels() }
  {
    m_backdrop.setDimensions( { 1, 1 } );
    m_backdrop.setColor( { .025F, .019F, .016F, 1 } );
    m_track.setColor( { .12F, .06F, .04F, 1 } );
    m_fill.setColor( { 1, .43F, .045F, 1 } );
    m_tip.setColor( { 1, .93F, .63F, 1 } );
    m_art.setTexture( assets.loadTexture( "hud-title" ) );
    m_keyboard.setTexture( assets.loadTexture( "hud-input-keyboard" ) );
    m_controller.setTexture( assets.loadTexture( "hud-input-gamepad" ) );
    m_disconnected.setTexture( assets.loadTexture( "hud-input-wait" ) );
    m_start.setTexture( assets.loadTexture( "hud-start" ) );
    m_padStart.setTexture( assets.loadTexture( "hud-start-pad" ) );
    m_loading.setTexture( assets.loadTexture( "hud-loading" ) );
    m_frame.setColor( { .54F, .36F, .18F, 1 } );
    m_panel.setColor( { .10F, .068F, .049F, 1 } );
    m_previous.setText( "‹" );
    m_next.setText( "›" );
    m_levelName.setColor( { 1, .92F, .77F, 1 } );
    m_levelType.setColor( { .87F, .63F, .36F, 1 } );
    const auto preferred =
        std::ranges::find( m_levels, preferredFolder, &LevelEntry::m_folder );
    select( preferred == m_levels.end()
                ? 0
                : static_cast< std::size_t >( preferred - m_levels.begin() ) );
  }

  auto StartScreen::select( std::size_t index ) -> void
  {
    m_selected = index;
    const auto& level = m_levels.at( index );
    m_levelName.setText( level.m_name );
    m_levelType.setText( level.m_type );
  }

  auto StartScreen::changeLevel( bool forward ) -> void
  {
    const auto count = m_levels.size();
    select( ( m_selected + ( forward ? 1 : count - 1 ) ) % count );
  }

  auto StartScreen::layout( glm::vec2 viewport, float progress, float opacity )
      -> void
  {
    if ( viewport.x <= 0 || viewport.y <= 0 )
      return;
    m_area = viewport;
    const glm::vec2 artwork{ 1672, 941 };
    const auto scale =
        std::min( viewport.x / artwork.x, viewport.y / artwork.y );
    const auto origin = ( viewport - artwork * scale ) * .5F;
    m_backdrop.setOpacity( opacity );
    const auto place = [ & ]( Rectangle& item, glm::vec2 position,
                              glm::vec2 size ) -> void
    {
      item.setPosition( ( origin + position * scale ) / viewport );
      item.setDimensions( size * scale / viewport );
      item.setOpacity( opacity );
    };
    place( m_art, {}, artwork );
    for ( auto* choice : { &m_keyboard, &m_controller, &m_disconnected } )
      place( *choice, { 52, 573 }, { 444, 104 } );
    place( m_frame, { 63, 694 }, { 422, 82 } );
    place( m_panel, { 65, 696 }, { 418, 78 } );
    place( m_levelType, { 124, 702 }, { 300, 24 } );
    place( m_levelName, { 124, 730 }, { 300, 36 } );
    place( m_previous, { 84, 705 }, { 32, 60 } );
    place( m_next, { 447, 705 }, { 32, 60 } );
    for ( auto* start : { &m_start, &m_padStart } )
      place( *start, { 52, 795 }, { 444, 84 } );
    constexpr glm::vec2 frame{ 48, 721 };
    constexpr auto track = frame + glm::vec2{ 30, 41 };
    const auto length = 556.F * progress;
    const auto tip = std::min( length, 5.F );
    place( m_loading, frame, { 616, 70 } );
    place( m_track, track, { 556, 12 } );
    place( m_fill, track, { length, 12 } );
    place( m_tip, track + glm::vec2{ length - tip, 0 }, { tip, 12 } );
  }

  auto StartScreen::setControlOpacity( float opacity ) -> void
  {
    for ( auto* control : { &m_keyboard, &m_controller, &m_disconnected,
                            &m_start, &m_padStart } )
      control->setOpacity( opacity );
    m_frame.setOpacity( opacity );
    m_panel.setOpacity( opacity );
    for ( auto* label : { &m_previous, &m_next, &m_levelName, &m_levelType } )
      label->setOpacity( opacity );
  }

  auto StartScreen::button( const GamepadState& pad ) -> bool
  {
    using Button = GamepadState::Button;
    const auto down = pad.m_buttons & ~m_pad.m_buttons;
    if ( down.test( static_cast< std::size_t >( Button::Up ) ) )
      changeLevel( false );
    if ( down.test( static_cast< std::size_t >( Button::Down ) ) )
      changeLevel( true );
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
    const auto local = [ & ]( const Rectangle& control ) -> glm::vec2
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
    const auto level = local( m_frame );
    const bool next = level.x >= .5F;
    if ( clicked && inside( level ) )
      changeLevel( next );
    const auto highlight = glm::vec4{ 1, .60F, .21F, 1 };
    m_previous.setColor( inside( level ) && !next ? highlight
                                                  : glm::vec4{ 1 } );
    m_next.setColor( inside( level ) && next ? highlight : glm::vec4{ 1 } );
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
        if ( event.m_key == Key::Up || event.m_key == Key::Down )
          changeLevel( event.m_key == Key::Down );
        if ( event.m_key == Key::Enter )
          start = true;
      }
    }
    return start;
  }

  auto StartScreen::draw( DrawInterface& renderer, bool loading ) const -> void
  {
    m_backdrop.draw( renderer );
    m_art.draw( renderer );
    if ( loading )
    {
      m_track.draw( renderer );
      m_fill.draw( renderer );
      m_tip.draw( renderer );
      m_loading.draw( renderer );
    }
    else
    {
      const auto& input = !m_pad.m_connected ? m_disconnected
                          : m_usePad         ? m_controller
                                             : m_keyboard;
      input.draw( renderer );
      m_frame.draw( renderer );
      m_panel.draw( renderer );
      m_levelType.draw( renderer );
      m_levelName.draw( renderer );
      if ( m_levels.size() > 1 )
      {
        m_previous.draw( renderer );
        m_next.draw( renderer );
      }
      ( m_usePad ? m_padStart : m_start ).draw( renderer );
    }
  }
}  // namespace chaingore
