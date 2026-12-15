#include "engine/AnimationContainer.h"

#include <cassert>
#include <span>

#include "engine/RenderQueue.h"

namespace engine
{
AnimationContainer::AnimationContainer( std::span<const FrameID> frames,
                                        double frameDuration )
    : m_frames( frames ), m_frameDuration( frameDuration )
{
  assert( !frames.empty() && frameDuration > 0.0 );
}

auto AnimationContainer::update( double deltaTime ) -> void
{
  m_elapsed += deltaTime;
  while ( m_elapsed >= m_frameDuration )
  {
    m_elapsed -= m_frameDuration;
    m_index = ( m_index + 1 ) % m_frames.size();
  }
}

auto AnimationContainer::reset() -> void
{
  m_elapsed = 0.0;
  m_index = 0;
}

auto AnimationContainer::getFrameId() const -> FrameID
{
  return m_frames[ m_index ];
}
}  // namespace engine
