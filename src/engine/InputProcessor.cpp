#include "engine/InputProcessor.h"

#include <optional>

#include "engine/EventQueue.h"

namespace engine
{
namespace
{
auto opposite( Key key ) -> std::optional<Key>
{
  switch ( key )
  {
    case Key::Left: return Key::Right;
    case Key::Right: return Key::Left;
    case Key::Up: return Key::Down;
    case Key::Down: return Key::Up;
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
    case Key::ReleaseAll: return std::nullopt;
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

    if ( event.key == Key::ReleaseAll )
    {
      m_realKeyStates.clear();
      m_virtualKeyStates.clear();
      events.push( event );
      continue;
    }

    const auto other = opposite( event.key );
    if ( !other )
    {
      events.push( event );
      continue;
    }

    m_realKeyStates[ event.key ] = event.pressed;
    if ( m_virtualKeyStates[ event.key ] == event.pressed )
    {
      continue;
    }

    if ( event.pressed && m_virtualKeyStates[ *other ] )
    {
      events.push( { .key = *other, .pressed = false } );
      m_virtualKeyStates[ *other ] = false;
    }

    events.push( event );
    m_virtualKeyStates[ event.key ] = event.pressed;

    if ( !event.pressed && m_realKeyStates[ *other ] )
    {
      events.push( { .key = *other, .pressed = true } );
      m_virtualKeyStates[ *other ] = true;
    }
  }
}
}  // namespace engine
