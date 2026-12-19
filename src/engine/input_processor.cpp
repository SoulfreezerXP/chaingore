#include "engine/input_processor.h"

#include <optional>

#include "engine/event_queue.h"

namespace engine
{
  namespace
  {
    auto opposite( Key key ) -> std::optional<Key>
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

      m_realKeyStates[ event.m_key ] = event.m_pressed;
      if ( m_virtualKeyStates[ event.m_key ] == event.m_pressed )
      {
        continue;
      }

      if ( event.m_pressed && m_virtualKeyStates[ *other ] )
      {
        events.push( { .m_key = *other, .m_pressed = false } );
        m_virtualKeyStates[ *other ] = false;
      }

      events.push( event );
      m_virtualKeyStates[ event.m_key ] = event.m_pressed;

      if ( !event.m_pressed && m_realKeyStates[ *other ] )
      {
        events.push( { .m_key = *other, .m_pressed = true } );
        m_virtualKeyStates[ *other ] = true;
      }
    }
  }
}  // namespace engine
