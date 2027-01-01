#include "engine/game/decal_emitter.h"

#include <glm/ext/vector_float3.hpp>
#include <utility>

#include "decal_system.h"
#include "engine/game/decal.h"
#include "engine/game/level.h"
#include "engine/game/surface_hit.h"

namespace engine::game
{
  DecalEmitter::DecalEmitter( Decal::Style style )
      : m_style{ std::move( style ) }
  {
    Decal::validate( m_style );
  }

  auto DecalEmitter::emit( Level& level, glm::vec3 from, glm::vec3 to ) const
      -> void
  {
    if ( const auto hit = level.traceSegment( from, to ) )
      emit( level, *hit );
  }

  auto DecalEmitter::emit( Level& level, const SurfaceHit& hit,
                           float scale ) const -> void
  {
    if ( !hit.m_receivesDecals )
      return;
    auto style = m_style;
    style.m_size *= scale;
    level.m_decalSystem->emit( level, hit, std::move( style ) );
  }
}  // namespace engine::game
