#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <vector>

#include "engine/game/decal.h"

namespace engine::game
{
  struct SurfaceHit;
  class RenderSubmissionInterface;

  // Level-owned marks are independent of their source. Permanent scene decals
  // are ordinary level entities and do not compete for these transient slots.
  class DecalSystem
  {
  public:
    auto emit( const SurfaceHit& hit, const Decal::Style& style ) -> void;
    auto update( double deltaTime ) -> void;
    auto draw( RenderSubmissionInterface& renderer ) const -> void;

  private:
    static constexpr std::size_t capacity = 512;
    // Stable storage, fresh entity identity for each emission. Reusing the
    // old ID would interpolate a recycled mark from its previous surface.
    using Slot = std::optional< Decal >;
    std::deque< Slot > m_marks;
    std::vector< Slot* > m_live;
    std::vector< Slot* > m_free;
  };
}  // namespace engine::game
