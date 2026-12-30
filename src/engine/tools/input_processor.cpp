#include "input_processor.h"

#include <map>
#include <optional>

#include "engine/game/event.h"
#include "event_queue.h"

namespace engine::tools
{
  namespace
  {
    auto hasKeyState( const std::map< game::Key, game::KeyAction >& states,
                      game::Key key, game::KeyAction action ) -> bool
    {
      const auto it = states.find( key );

      return it != states.end() && it->second == action;
    }

    auto opposite( game::Key key ) -> std::optional< game::Key >
    {
      if ( key == game::Key::Left )
        return game::Key::Right;
      if ( key == game::Key::Right )
        return game::Key::Left;
      if ( key == game::Key::Up )
        return game::Key::Down;
      if ( key == game::Key::Down )
        return game::Key::Up;
      return std::nullopt;
    }
  }  // namespace

  auto InputProcessor::process( game::Event event, EventQueue& eventQueue,
                                double tickStartMs ) -> void
  {
    event.m_tickOffsetMs = event.m_timestampMs - tickStartMs;

    if ( event.m_type == game::EventType::MouseMotion ||
         event.m_type == game::EventType::Gamepad )
    {
      eventQueue.push( event );
      return;
    }

    if ( event.m_key == game::Key::ReleaseAll )
    {
      m_physicalKeyStates.clear();
      m_effectiveKeyStates.clear();
      eventQueue.push( event );

      return;
    }

    const auto other = opposite( event.m_key );

    if ( !other )
    {
      eventQueue.push( event );

      return;
    }

    m_physicalKeyStates[ event.m_key ] = event.m_action;

    if ( hasKeyState( m_effectiveKeyStates, event.m_key, event.m_action ) )
      return;

    if ( event.m_action == game::KeyAction::Pressed &&
         hasKeyState( m_physicalKeyStates, *other, game::KeyAction::Pressed ) )
    {
      eventQueue.push( { .m_key = *other,
                         .m_action = game::KeyAction::Released,
                         .m_timestampMs = event.m_timestampMs,
                         .m_tickOffsetMs = event.m_tickOffsetMs } );
      m_effectiveKeyStates[ *other ] = game::KeyAction::Released;
    }

    eventQueue.push( event );
    m_effectiveKeyStates[ event.m_key ] = event.m_action;

    if ( event.m_action == game::KeyAction::Released &&
         hasKeyState( m_physicalKeyStates, *other, game::KeyAction::Pressed ) )
    {
      eventQueue.push( { .m_key = *other,
                         .m_action = game::KeyAction::Pressed,
                         .m_timestampMs = event.m_timestampMs,
                         .m_tickOffsetMs = event.m_tickOffsetMs } );
      m_effectiveKeyStates[ *other ] = game::KeyAction::Pressed;
    }
  }
}  // namespace engine::tools
