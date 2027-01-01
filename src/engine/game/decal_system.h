#pragma once

#include <deque>

#include "engine/game/decal.h"

namespace engine::game
{
  class DecalSystem
  {
  public:
    auto emit( const Level& level, const SurfaceHit& hit, Decal::Style style )
        -> void;
    auto update( const Level& level, double deltaTime ) -> void;
    auto draw( DrawInterface& renderer ) const -> void;

  private:
    std::deque< Decal > m_marks;
  };
}  // namespace engine::game
