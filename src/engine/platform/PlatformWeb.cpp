#include <emscripten/html5.h>

#include <string_view>

#include "engine/Engine.h"
#include "engine/EventQueue.h"
#include "engine/platform/Platform.h"

namespace engine::Platform
{
namespace
{
auto onKeyDown( int, const EmscriptenKeyboardEvent* event, void* data ) -> bool
{
  if ( !event->repeat && std::string_view{ event->key } == "Escape" )
  {
    static_cast<EventQueue*>( data )->push( Event::Escape );
    return true;
  }
  return false;
}

auto onFrame( double time, void* data ) -> bool
{
  return static_cast<Engine*>( data )->loop( time );
}

auto onVisibility( int, const EmscriptenVisibilityChangeEvent* event,
                   void* data ) -> bool
{
  static_cast<Engine*>( data )->setPaused( event->hidden );
  return false;
}
}  // namespace

auto run( Engine& engine, EventQueue& eventQueue ) -> void
{
  emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &eventQueue,
                                   false, onKeyDown );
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
}
}  // namespace engine::Platform
