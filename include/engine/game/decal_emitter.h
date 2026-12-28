#pragma once

#include "engine/game/decal.h"
#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;
  struct SurfaceHit;

  // An attached source can leave a mark at its own +Z ray's first hit
  // or at a contact already resolved by the simulation.
  class DecalEmitter : public Entity
  {
  public:
    explicit DecalEmitter( Decal::Style style );
    auto emit( float reach ) const -> void;
    auto emit( const SurfaceHit& hit, float scale = 1.F ) const -> void;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    Decal::Style m_style;
  };
}  // namespace engine::game
