#include "engine/platform/Platform.h"

#include <emscripten/html5.h>

#include <string_view>

#include "engine/EventQueue.h"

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
}  // namespace

auto run( FrameCallback callback, void* data, EventQueue& eventQueue ) -> void
{
  emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, &eventQueue,
                                   false, onKeyDown );
  emscripten_request_animation_frame_loop( callback, data );
}

auto terminate() -> void
{
  emscripten_set_keydown_callback( EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                   false, nullptr );
}
}  // namespace engine::Platform
