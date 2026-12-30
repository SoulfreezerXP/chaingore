#include "input_processor.h"

#include <map>
#include <optional>

#include "event_queue.h"
#include "engine/game/event.h"

namespace engine::tools
{
  namespace
  {
    auto hasKeyState( const std::map< game::Key, game::KeyAction >& states, game::Key key,
                      game::KeyAction action ) -> bool
    {
      const auto it = states.find( key );

      return it != states.end() && it->second == action;
    }

    auto opposite( game::Key key ) -> std::optional< game::Key >
    {
      switch ( key )
      {
        case game::Key::Left:
          return game::Key::Right;
        case game::Key::Right:
          return game::Key::Left;
        case game::Key::Up:
          return game::Key::Down;
        case game::Key::Down:
          return game::Key::Up;
        case game::Key::Escape:
        case game::Key::Enter:
        case game::Key::A:
        case game::Key::D:
        case game::Key::W:
        case game::Key::S:
        case game::Key::Space:
        case game::Key::Q:
        case game::Key::E:
        case game::Key::R:
        case game::Key::B:
        case game::Key::T:
        case game::Key::N:
        case game::Key::V:
        case game::Key::K:
        case game::Key::G:
        case game::Key::H:
        case game::Key::I:
        case game::Key::M:
        case game::Key::ShiftLeft:
        case game::Key::ShiftRight:
        case game::Key::MouseMiddle:
        case game::Key::MouseRight:
        case game::Key::F1:
        case game::Key::F5:
        case game::Key::F6:
        case game::Key::F7:
        case game::Key::F8:
        case game::Key::Other:
        case game::Key::MouseLeft:
        case game::Key::ReleaseAll:
          return std::nullopt;
      }

      return std::nullopt;
    }
  }  // namespace

  auto InputProcessor::process( InputQueue& inputQueue, EventQueue& eventQueue,
                                double tickStartMs ) -> void
  {
    while ( !inputQueue.empty() )
    {
      auto event = inputQueue.front();
      inputQueue.pop();
      event.m_tickOffsetMs = event.m_timestampMs - tickStartMs;

      if ( event.m_type == game::EventType::MouseMotion ||
           event.m_type == game::EventType::Gamepad )
      {
        eventQueue.push( event );
        continue;
      }

      if ( event.m_key == game::Key::ReleaseAll )
      {
        m_physicalKeyStates.clear();
        m_effectiveKeyStates.clear();
        eventQueue.push( event );

        continue;
      }

      const auto toggle = [ &event ]( game::Key key, bool& visible ) -> bool
      {
        if ( event.m_key != key )
          return false;
        if ( event.m_action == game::KeyAction::Pressed )
          visible = !visible;
        return true;
      };
      if ( toggle( game::Key::F1, m_metricsVisible ) ||
           toggle( game::Key::F5, m_collisionDebug.m_maximum ) ||
           toggle( game::Key::F6, m_collisionDebug.m_current ) ||
           toggle( game::Key::F7, m_collisionDebug.m_natural ) ||
           toggle( game::Key::F8, m_collisionDebug.m_mesh ) )
        continue;

      const auto other = opposite( event.m_key );

      if ( !other )
      {
        eventQueue.push( event );

        continue;
      }

      m_physicalKeyStates[ event.m_key ] = event.m_action;

      if ( hasKeyState( m_effectiveKeyStates, event.m_key, event.m_action ) )
        continue;

      if ( event.m_action == game::KeyAction::Pressed &&
           hasKeyState( m_physicalKeyStates, *other,
                        game::KeyAction::Pressed ) )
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
           hasKeyState( m_physicalKeyStates, *other,
                        game::KeyAction::Pressed ) )
      {
        eventQueue.push( { .m_key = *other,
                           .m_action = game::KeyAction::Pressed,
                           .m_timestampMs = event.m_timestampMs,
                           .m_tickOffsetMs = event.m_tickOffsetMs } );
        m_effectiveKeyStates[ *other ] = game::KeyAction::Pressed;
      }
    }
  }
}  // namespace engine::tools
