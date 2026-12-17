#pragma once

#include "engine/RenderQueue.h"

namespace engine
{
class Renderer
{
public:
  virtual ~Renderer() = default;
  virtual auto initialize() -> bool = 0;
  virtual auto render( const RenderQueue& renderQueue ) -> void = 0;
  virtual auto terminate() -> void = 0;
};
}  // namespace engine
