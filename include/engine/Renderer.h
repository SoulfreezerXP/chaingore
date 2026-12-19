#pragma once

#include <cstddef>

#include "engine/RenderQueue.h"

namespace engine
{
struct RenderStats
{
  std::size_t drawCalls{};
  std::size_t triangles{};
  std::size_t shadowDrawCalls{};
  std::size_t shadowTriangles{};
  std::size_t meshUploads{};
  std::size_t textureUploads{};
};

class Renderer
{
public:
  virtual ~Renderer() = default;
  virtual auto initialize() -> bool = 0;
  virtual auto render( const RenderQueue& renderQueue ) -> void = 0;
  [[nodiscard]] virtual auto stats() const -> RenderStats { return {}; }
  virtual auto terminate() -> void = 0;
};
}  // namespace engine
