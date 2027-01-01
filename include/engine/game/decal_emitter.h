#pragma once

#include <glm/ext/vector_float3.hpp>

#include "engine/game/decal.h"

namespace engine::game
{
  class Level;
  struct SurfaceHit;

  class DecalEmitter
  {
  public:
    explicit DecalEmitter( Decal::Style style );
    auto emit( Level& level, glm::vec3 from, glm::vec3 to ) const -> void;
    auto emit( Level& level, const SurfaceHit& hit, float scale = 1.F ) const
        -> void;

  private:
    Decal::Style m_style;
  };
}  // namespace engine::game
