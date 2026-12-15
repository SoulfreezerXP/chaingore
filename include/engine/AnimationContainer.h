#pragma once

#include <cstddef>
#include <span>

#include "engine/RenderQueue.h"

namespace engine
{
class AnimationContainer
{
public:
  AnimationContainer( std::span<const FrameID> frames, double frameDuration );
  auto update( double deltaTime ) -> void;
  auto reset() -> void;
  [[nodiscard]] auto getFrameId() const -> FrameID;

private:
  std::span<const FrameID> m_frames;
  double m_frameDuration;
  double m_elapsed{};
  std::size_t m_index{};
};
}  // namespace engine
