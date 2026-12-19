#include "engine/input_processor.h"

#include <map>
#include <optional>

#include "engine/event_queue.h"

namespace engine
{
  namespace
  {
    auto hasKeyState( const std::map< Key, KeyAction >& states, Key key,
                      KeyAction action ) -> bool
    {
      const auto it = states.find( key );
      return it != states.end() && it->second == action;
    }

    auto opposite( Key key ) -> std::optional< Key >
    {
      switch ( key )
      {
        case Key::Left:
          return Key::Right;
        case Key::Right:
          return Key::Left;
        case Key::Up:
          return Key::Down;
        case Key::Down:
          return Key::Up;
        case Key::Escape:
        case Key::A:
        case Key::D:
        case Key::W:
        case Key::S:
        case Key::Space:
        case Key::Q:
        case Key::E:
        case Key::R:
        case Key::B:
        case Key::N:
        case Key::V:
        case Key::K:
        case Key::G:
        case Key::ReleaseAll:
          return std::nullopt;
      }
      return std::nullopt;
    }
  }  // namespace

  auto InputProcessor::process( InputQueue& input, EventQueue& events ) -> void
  {
    while ( !input.empty() )
    {
      const auto event = input.front();
      input.pop();

      if ( event.m_key == Key::ReleaseAll )
      {
        m_realKeyStates.clear();
        m_virtualKeyStates.clear();
        events.push( event );
        continue;
      }

      const auto other = opposite( event.m_key );
      if ( !other )
      {
        events.push( event );
        continue;
      }

      m_realKeyStates[ event.m_key ] = event.m_action;
      if ( hasKeyState( m_virtualKeyStates, event.m_key, event.m_action ) )
      {
        continue;
      }

      if ( event.m_action == KeyAction::Pressed &&
           hasKeyState( m_realKeyStates, *other, KeyAction::Pressed ) )
      {
        events.push( { .m_key = *other, .m_action = KeyAction::Released } );
        m_virtualKeyStates[ *other ] = KeyAction::Released;
      }

      events.push( event );
      m_virtualKeyStates[ event.m_key ] = event.m_action;

      if ( event.m_action == KeyAction::Released &&
           hasKeyState( m_realKeyStates, *other, KeyAction::Pressed ) )
      {
        events.push( { .m_key = *other, .m_action = KeyAction::Pressed } );
        m_virtualKeyStates[ *other ] = KeyAction::Pressed;
      }
    }
  }
}  // namespace engine
