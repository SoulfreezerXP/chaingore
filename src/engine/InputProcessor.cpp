#include "engine/InputProcessor.h"

#include "engine/EventQueue.h"

namespace engine
{
auto InputProcessor::process( InputQueue& input, EventQueue& events ) const
    -> void
{
  while ( !input.empty() )
  {
    events.push( input.front() );
    input.pop();
  }
}
}  // namespace engine
