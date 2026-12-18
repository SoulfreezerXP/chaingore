#include <emscripten/em_types.h>
#include <emscripten/html5.h>
#include <emscripten/html5_webgl.h>

#include <array>
#include <string_view>
#include <utility>

#include "PerformanceOverlay.h"
#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/InputProcessor.h"
#include "engine/platform/Platform.h"

namespace engine::Platform
{
namespace
{
auto onKey( int eventType, const EmscriptenKeyboardEvent* event, void* data )
    -> bool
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
        static_cast<InputQueue*>( data )->push(
            { .key = key, .pressed = eventType == EMSCRIPTEN_EVENT_KEYDOWN } );
      }
      return true;
    }
  }
  return false;
}

auto onFrame( double time, void* data ) -> bool
{
  auto& engine = *static_cast<Engine*>( data );
  int width{};
  int height{};
  if ( emscripten_webgl_get_drawing_buffer_size(
           emscripten_webgl_get_current_context(), &width, &height ) ==
       EMSCRIPTEN_RESULT_SUCCESS )
  {
    engine.setViewport( width, height );
  }
  return runFrameWithPerformanceOverlay( engine, time );
}

auto onVisibility( int, const EmscriptenVisibilityChangeEvent* event,
                   void* data ) -> bool
{
  static_cast<Engine*>( data )->setPaused( event->hidden );
  return false;
}
}  // namespace

auto initialize() -> bool
{
  EmscriptenWebGLContextAttributes attributes{};
  emscripten_webgl_init_context_attributes( &attributes );
  attributes.majorVersion = 2;
  attributes.alpha = false;
  attributes.depth = true;
  attributes.antialias = false;
  const auto context =
      emscripten_webgl_create_context( "#canvas", &attributes );
  if ( context <= 0 )
  {
    return false;
  }
  if ( emscripten_webgl_make_context_current( context ) !=
       EMSCRIPTEN_RESULT_SUCCESS )
  {
    emscripten_webgl_destroy_context( context );
    return false;
  }
  return true;
}

auto run( Engine& engine, InputQueue& inputQueue ) -> void
{
  emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                   false, onKey );
  emscripten_set_keyup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &inputQueue,
                                 false, onKey );
  emscripten_set_visibilitychange_callback( &engine, false, onVisibility );
  EmscriptenVisibilityChangeEvent visibility{};
  const auto result = emscripten_get_visibility_status( &visibility );
  if ( result == EMSCRIPTEN_RESULT_SUCCESS )
  {
    engine.setPaused( visibility.hidden );
  }
  emscripten_request_animation_frame_loop( onFrame, &engine );
}

auto terminate() -> void
{
  emscripten_set_visibilitychange_callback( nullptr, false, nullptr );
  emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                   false, nullptr );
  emscripten_set_keyup_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false,
                                 nullptr );
  const auto context = emscripten_webgl_get_current_context();
  if ( context > 0 )
  {
    emscripten_webgl_destroy_context( context );
  }
}
}  // namespace engine::Platform
