#include <emscripten/em_types.h>
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <string_view>
#include <utility>

#include "../engine.h"
#include "../tools/input_processor.h"
#include "engine/game/asset_id.h"
#include "engine/game/event.h"
#include "engine/game/sound.h"
#include "platform.h"

extern "C"
{
  auto webRequestFullscreen() -> void;
  auto webSetRelativeMouse( int enabled ) -> void;
  auto webPreloadSound( std::uint64_t soundId, const char* bytes,
                        std::size_t byteCount ) -> void;
  auto webPlaySound( std::uint64_t soundId, const char* bytes,
                     std::size_t byteCount ) -> void;
  auto webStartSoundLoop( std::uint64_t soundId, const char* bytes,
                          std::size_t byteCount ) -> void;
  auto webStopSoundLoop( std::uint64_t soundId ) -> void;
  auto webPlayMusic( std::uint64_t soundId, const char* bytes,
                     std::size_t byteCount, float fadeSeconds,
                     float startSeconds ) -> void;
  auto webStopMusic( float fadeSeconds ) -> void;
  auto webDuckMusic( float gain, float recoverySeconds, float holdSeconds )
      -> void;
  auto webReleaseSound( std::uint64_t soundId ) -> void;
  auto webPauseSounds( int paused ) -> void;
  auto webReleaseSounds() -> void;
}

namespace engine::platform
{
  namespace
  {
    // A user can release the pointer with Escape while the game still wants
    // relative movement. A fresh press then restores it without firing.
    game::MouseMode mouseMode{ game::MouseMode::Absolute };
    game::GamepadState previousPad{};
    bool focused{ true };

    auto readGamepad() -> game::Event
    {
      game::Event event{ .m_type = game::EventType::Gamepad,
                         .m_key = game::Key::Other };
      if ( emscripten_sample_gamepad_data() != EMSCRIPTEN_RESULT_SUCCESS )
        return event;
      const auto count = emscripten_get_num_gamepads();
      for ( int index = 0; index < count; ++index )
      {
        EmscriptenGamepadEvent data{};
        if ( emscripten_get_gamepad_status( index, &data ) !=
                 EMSCRIPTEN_RESULT_SUCCESS ||
             !data.connected ||
             std::string_view{ data.mapping } != "standard" ||
             data.numAxes < 4 || data.numButtons < 16 )
          continue;
        event.m_timestampMs = data.timestamp;
        auto& pad = event.m_gamepad;
        pad.m_connected = true;
        pad.m_leftStick = { data.axis[ 0 ], data.axis[ 1 ] };
        pad.m_rightStick = { data.axis[ 2 ], data.axis[ 3 ] };
        using Button = game::GamepadState::Button;
        pad.m_leftTrigger = static_cast< float >(
            data.analogButton[ std::to_underlying( Button::LeftTrigger ) ] );
        pad.m_rightTrigger = static_cast< float >(
            data.analogButton[ std::to_underlying( Button::RightTrigger ) ] );
        for ( std::size_t i = 0; i < pad.m_buttons.size(); ++i )
          pad.m_buttons[ i ] = data.digitalButton[ i ];
        break;
      }
      return event;
    }

    auto pointerLocked() -> bool
    {
      EmscriptenPointerlockChangeEvent status{};
      return emscripten_get_pointerlock_status( &status ) ==
                 EMSCRIPTEN_RESULT_SUCCESS &&
             status.isActive;
    }

    auto onMouseButton( int type, const EmscriptenMouseEvent* event,
                        void* data ) -> bool
    {
      constexpr std::array buttons{
          game::Key::MouseLeft, game::Key::MouseMiddle, game::Key::MouseRight };
      if ( event->button >= buttons.size() )
        return false;

      if ( mouseMode == game::MouseMode::Relative && !pointerLocked() )
      {
        if ( type == EMSCRIPTEN_EVENT_MOUSEDOWN )
          webSetRelativeMouse( 1 );
        return false;
      }

      game::Event button{ .m_type = game::EventType::MouseButton,
                          .m_key = buttons[ event->button ],
                          .m_action = type == EMSCRIPTEN_EVENT_MOUSEDOWN
                                          ? game::KeyAction::Pressed
                                          : game::KeyAction::Released,
                          .m_timestampMs = event->timestamp };
      if ( mouseMode == game::MouseMode::Absolute )
        button.m_pointerPosition.emplace( event->targetX, event->targetY );
      static_cast< tools::InputQueue* >( data )->push( button );
      return event->button == 1;  // Suppress browser autoscroll.
    }

    auto onPointerLockChange( int, const EmscriptenPointerlockChangeEvent* event,
                              void* data ) -> bool
    {
      // Escape can release the pointer before the button-up event arrives.
      if ( !event->isActive )
        for ( auto key : { game::Key::MouseLeft, game::Key::MouseRight } )
          static_cast< tools::InputQueue* >( data )->push(
              { .m_type = game::EventType::MouseButton,
                .m_key = key,
                .m_action = game::KeyAction::Released,
                .m_timestampMs = emscripten_get_now() } );
      return false;
    }

    auto onMouseMove( int, const EmscriptenMouseEvent* event, void* data )
        -> bool
    {
      if ( mouseMode == game::MouseMode::Absolute )
      {
        static_cast< tools::InputQueue* >( data )->push(
            { .m_type = game::EventType::MouseMotion,
              .m_pointerPosition = glm::vec2{ event->targetX, event->targetY },
              .m_timestampMs = event->timestamp } );
        return false;
      }

      // Dragging also works if the browser denies pointer lock.
      if ( ( event->buttons & 1U ) == 0 && !pointerLocked() )
        return false;

      if ( event->movementX != 0 || event->movementY != 0 )
        static_cast< tools::InputQueue* >( data )->push(
            { .m_type = game::EventType::MouseMotion,
              .m_deltaX = event->movementX,
              .m_deltaY = event->movementY,
              .m_timestampMs = event->timestamp } );

      return false;
    }

    auto onKey( int eventType, const EmscriptenKeyboardEvent* event,
                void* data ) -> bool
    {
      constexpr std::array keys{
          std::pair{ std::string_view{ "F1" }, game::Key::F1 },
          std::pair{ std::string_view{ "F5" }, game::Key::F5 },
          std::pair{ std::string_view{ "F6" }, game::Key::F6 },
          std::pair{ std::string_view{ "F7" }, game::Key::F7 },
          std::pair{ std::string_view{ "F8" }, game::Key::F8 },
          std::pair{ std::string_view{ "Escape" }, game::Key::Escape },
          std::pair{ std::string_view{ "Enter" }, game::Key::Enter },
          std::pair{ std::string_view{ "NumpadEnter" }, game::Key::Enter },
          std::pair{ std::string_view{ "ArrowLeft" }, game::Key::Left },
          std::pair{ std::string_view{ "ArrowRight" }, game::Key::Right },
          std::pair{ std::string_view{ "ArrowUp" }, game::Key::Up },
          std::pair{ std::string_view{ "ArrowDown" }, game::Key::Down },
          std::pair{ std::string_view{ "KeyA" }, game::Key::A },
          std::pair{ std::string_view{ "KeyD" }, game::Key::D },
          std::pair{ std::string_view{ "KeyW" }, game::Key::W },
          std::pair{ std::string_view{ "KeyS" }, game::Key::S },
          std::pair{ std::string_view{ "ShiftLeft" }, game::Key::ShiftLeft },
          std::pair{ std::string_view{ "ShiftRight" }, game::Key::ShiftRight },
          std::pair{ std::string_view{ "Space" }, game::Key::Space },
          std::pair{ std::string_view{ "KeyQ" }, game::Key::Q },
          std::pair{ std::string_view{ "KeyE" }, game::Key::E },
          std::pair{ std::string_view{ "KeyR" }, game::Key::R },
          std::pair{ std::string_view{ "KeyB" }, game::Key::B },
          std::pair{ std::string_view{ "KeyT" }, game::Key::T },
          std::pair{ std::string_view{ "KeyN" }, game::Key::N },
          std::pair{ std::string_view{ "KeyV" }, game::Key::V },
          std::pair{ std::string_view{ "KeyK" }, game::Key::K },
          std::pair{ std::string_view{ "KeyI" }, game::Key::I },
          std::pair{ std::string_view{ "KeyM" }, game::Key::M },
          std::pair{ std::string_view{ "KeyH" }, game::Key::H },
          std::pair{ std::string_view{ "KeyG" }, game::Key::G } };

      for ( const auto& [ code, key ] : keys )
      {
        if ( code == event->code )
        {
          // Let the browser release the pointer without quitting the game.
          if ( key == game::Key::Escape && pointerLocked() )
            return false;

          if ( !event->repeat )
          {
            static_cast< tools::InputQueue* >( data )->push(
                { .m_key = key,
                  .m_action = eventType == EMSCRIPTEN_EVENT_KEYDOWN
                                  ? game::KeyAction::Pressed
                                  : game::KeyAction::Released,
                  .m_timestampMs = event->timestamp } );
          }

          return true;
        }
      }

      // Let prompts listen for unmapped keys without swallowing browser
      // shortcuts.
      if ( !event->repeat && eventType == EMSCRIPTEN_EVENT_KEYDOWN )
        static_cast< tools::InputQueue* >( data )->push(
            { .m_key = game::Key::Other,
              .m_action = game::KeyAction::Pressed,
              .m_timestampMs = event->timestamp } );
      return false;
    }

    auto onVisibility( int, const EmscriptenVisibilityChangeEvent* event,
                       void* data ) -> bool
    {
      static_cast< Engine* >( data )->setPaused( event->hidden );

      return false;
    }

    auto onFocusChange( int type, const EmscriptenFocusEvent*, void* data )
        -> bool
    {
      focused = type == EMSCRIPTEN_EVENT_FOCUS;
      if ( !focused )
        static_cast< tools::InputQueue* >( data )->push(
            { .m_key = game::Key::ReleaseAll,
              .m_timestampMs = emscripten_get_now() } );

      return false;
    }
  }  // namespace

  auto Platform::pollGamepad( tools::InputQueue& inputQueue ) -> void
  {
    if ( !focused )
      return;
    auto event = readGamepad();
    if ( event.m_gamepad == previousPad )
      return;
    previousPad = event.m_gamepad;
    if ( !std::isfinite( event.m_timestampMs ) || event.m_timestampMs <= 0.0 )
      event.m_timestampMs = emscripten_get_now();
    inputQueue.push( event );
  }

  auto Platform::setMouseMode( game::MouseMode mode ) -> void
  {
    mouseMode = mode;
    webSetRelativeMouse( mode == game::MouseMode::Relative ? 1 : 0 );
  }

  auto Platform::requestFullscreen() -> void
  {
    webRequestFullscreen();
  }

  auto Platform::preloadSound( const game::Sound& sound ) -> void
  {
    const auto bytes = sound.encodedBytes();
    webPreloadSound( std::to_underlying( sound.id() ), bytes.data(),
                     bytes.size() );
  }

  auto Platform::playSound( const game::Sound& sound ) -> void
  {
    const auto bytes = sound.encodedBytes();
    webPlaySound( std::to_underlying( sound.id() ), bytes.data(),
                  bytes.size() );
  }

  auto Platform::startSoundLoop( const game::Sound& sound ) -> void
  {
    const auto bytes = sound.encodedBytes();
    webStartSoundLoop( std::to_underlying( sound.id() ), bytes.data(),
                       bytes.size() );
  }

  auto Platform::stopSoundLoop( game::AssetId soundId ) -> void
  {
    webStopSoundLoop( std::to_underlying( soundId ) );
  }

  auto Platform::playMusic( const game::Sound& sound, float fadeSeconds,
                            float startSeconds ) -> void
  {
    const auto bytes = sound.encodedBytes();
    webPlayMusic( std::to_underlying( sound.id() ), bytes.data(), bytes.size(),
                  fadeSeconds, startSeconds );
  }

  auto Platform::stopMusic( float fadeSeconds ) -> void
  {
    webStopMusic( fadeSeconds );
  }

  auto Platform::duckMusic( float gain, float recoverySeconds,
                            float holdSeconds ) -> void
  {
    webDuckMusic( gain, recoverySeconds, holdSeconds );
  }

  auto Platform::releaseSound( game::AssetId soundId ) -> void
  {
    webReleaseSound( std::to_underlying( soundId ) );
  }

  auto Platform::pauseSounds( bool paused ) -> void
  {
    webPauseSounds( paused ? 1 : 0 );
  }

  auto Platform::viewportDimensions() -> glm::vec2
  {
    double width{};
    double height{};

    if ( emscripten_get_element_css_size( "#canvas", &width, &height ) !=
             EMSCRIPTEN_RESULT_SUCCESS ||
         !std::isfinite( width ) || !std::isfinite( height ) ||
         width <= 0.0 || height <= 0.0 )
      return {};

    return { static_cast< float >( width ), static_cast< float >( height ) };
  }

  auto Platform::time() -> double
  {
    return emscripten_get_now() / 1000.0;
  }

  auto Platform::onFrame( double timestampMs, void* data ) -> bool
  {
    // Use the display timestamp even when the callback itself starts late.
    return static_cast< Engine* >( data )->processFrame( timestampMs / 1000.0 );
  }

  auto Platform::run( Engine& engine, tools::InputQueue& inputQueue ) -> void
  {
    emscripten_set_mousedown_callback( "#canvas", &inputQueue, false, onMouseButton );
    emscripten_set_mouseup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                     false, onMouseButton );
    emscripten_set_pointerlockchange_callback( EMSCRIPTEN_EVENT_TARGET_DOCUMENT,
                                                &inputQueue, false, onPointerLockChange );
    emscripten_set_mousemove_callback( "#canvas", &inputQueue, false,
                                       onMouseMove );
    emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW,
                                     &inputQueue, false, onKey );
    emscripten_set_keyup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                   false, onKey );
    previousPad = {};
    focused = true;
    emscripten_set_focus_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                   false, onFocusChange );
    emscripten_set_blur_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                  false, onFocusChange );
    emscripten_set_visibilitychange_callback( &engine, false, onVisibility );

    EmscriptenVisibilityChangeEvent visibility{};

    if ( emscripten_get_visibility_status( &visibility ) ==
         EMSCRIPTEN_RESULT_SUCCESS )
    {
      engine.setPaused( visibility.hidden );
    }

    emscripten_request_animation_frame_loop( onFrame, &engine );
  }

  auto Platform::terminate() -> void
  {
    webReleaseSounds();
    emscripten_set_mousedown_callback( "#canvas", nullptr, false, nullptr );
    emscripten_set_mouseup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false, nullptr );
    emscripten_set_pointerlockchange_callback( EMSCRIPTEN_EVENT_TARGET_DOCUMENT,
                                                nullptr, false, nullptr );
    emscripten_set_mousemove_callback( "#canvas", nullptr, false, nullptr );
    setMouseMode( game::MouseMode::Absolute );
    emscripten_set_visibilitychange_callback( nullptr, false, nullptr );
    emscripten_set_blur_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                  false, nullptr );
    emscripten_set_focus_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                   false, nullptr );
    emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                     false, nullptr );
    emscripten_set_keyup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                   false, nullptr );
  }
}  // namespace engine::platform
