#include <emscripten/em_types.h>
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include <array>
#include <cmath>
#include <glm/ext/vector_float2.hpp>
#include <string_view>
#include <utility>

#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/input_processor.h"
#include "engine/platform/platform.h"

namespace engine
{
  namespace
  {
    auto onKey( int eventType, const EmscriptenKeyboardEvent* event,
                void* data ) -> bool
    {
      constexpr std::array keys{
          std::pair{ std::string_view{ "Escape" }, Key::Escape },
          std::pair{ std::string_view{ "ArrowLeft" }, Key::Left },
          std::pair{ std::string_view{ "ArrowRight" }, Key::Right },
          std::pair{ std::string_view{ "ArrowUp" }, Key::Up },
          std::pair{ std::string_view{ "ArrowDown" }, Key::Down },
          std::pair{ std::string_view{ "KeyA" }, Key::A },
          std::pair{ std::string_view{ "KeyD" }, Key::D },
          std::pair{ std::string_view{ "KeyW" }, Key::W },
          std::pair{ std::string_view{ "KeyS" }, Key::S },
          std::pair{ std::string_view{ "Space" }, Key::Space },
          std::pair{ std::string_view{ "KeyQ" }, Key::Q },
          std::pair{ std::string_view{ "KeyE" }, Key::E },
          std::pair{ std::string_view{ "KeyR" }, Key::R },
          std::pair{ std::string_view{ "KeyB" }, Key::B },
          std::pair{ std::string_view{ "KeyN" }, Key::N },
          std::pair{ std::string_view{ "KeyV" }, Key::V },
          std::pair{ std::string_view{ "KeyK" }, Key::K },
          std::pair{ std::string_view{ "KeyG" }, Key::G } };

      for ( const auto& [ code, key ] : keys )
      {
        if ( code == event->code )
        {
          if ( !event->repeat )
          {
            static_cast< InputQueue* >( data )->push(
                { .m_key = key,
                  .m_action = eventType == EMSCRIPTEN_EVENT_KEYDOWN
                                  ? KeyAction::Pressed
                                  : KeyAction::Released } );
          }

          return true;
        }
      }

      return false;
    }

    auto onVisibility( int, const EmscriptenVisibilityChangeEvent* event,
                       void* data ) -> bool
    {
      static_cast< Engine* >( data )->setPaused( event->hidden );

      return false;
    }

    auto onBlur( int, const EmscriptenFocusEvent*, void* data ) -> bool
    {
      static_cast< InputQueue* >( data )->push( { .m_key = Key::ReleaseAll } );

      return false;
    }
  }  // namespace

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

  auto Platform::onFrame( double, void* data ) -> bool
  {
    return static_cast< Engine* >( data )->loop();
  }

  auto Platform::run( Engine& engine, InputQueue& inputQueue ) -> void
  {
    emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW,
                                     &inputQueue, false, onKey );
    emscripten_set_keyup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                   false, onKey );
    emscripten_set_blur_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                  false, onBlur );
    emscripten_set_visibilitychange_callback( &engine, false, onVisibility );

    EmscriptenVisibilityChangeEvent visibility{};

    if ( emscripten_get_visibility_status( &visibility ) ==
         EMSCRIPTEN_RESULT_SUCCESS )
    {
      engine.setPaused( visibility.hidden );
    }

    engine.m_currentTime = time();
    emscripten_request_animation_frame_loop( onFrame, &engine );
  }

  auto Platform::terminate() -> void
  {
    emscripten_set_visibilitychange_callback( nullptr, false, nullptr );
    emscripten_set_blur_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                  false, nullptr );
    emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                     false, nullptr );
    emscripten_set_keyup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                   false, nullptr );
  }
}  // namespace engine
