#include "engine/game/decal_emitter.h"

#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <stdexcept>
#include <utility>

#include "decal_system.h"
#include "engine/game/decal.h"
#include "engine/game/entity.h"
#include "engine/game/level.h"
#include "engine/game/surface_hit.h"

namespace engine::game
{
  DecalEmitter::DecalEmitter( Decal::Style style )
      : m_style{ std::move( style ) }
  {
    Decal::validate( m_style );
    if ( m_style.m_lifetime == 0 )
      throw std::invalid_argument( "Emitted decals need a finite lifetime" );
    setUpdatePolicy( UpdatePolicy::Never );
  }

  auto DecalEmitter::emit( float reach ) const -> void
  {
    const auto r = rotation();
    const glm::vec3 direction{ std::sin( r.y ) * std::cos( r.x ),
                               -std::sin( r.x ),
                               std::cos( r.y ) * std::cos( r.x ) };
    if ( const auto hit = level().traceSegment(
             position(), position() + direction * reach ) )
      emit( *hit );
  }

  auto DecalEmitter::emit( const SurfaceHit& hit, float scale ) const -> void
  {
    if ( !hit.m_entity || !sharesLevel( *hit.m_entity ) )
      throw std::invalid_argument(
          "Decal receiver must belong to the same level" );
    auto style = m_style;
    style.m_size *= scale;
    level().m_decalSystem->emit( hit, style );
  }

  auto DecalEmitter::update( double ) -> void
  {
  }

  auto DecalEmitter::draw( RenderSubmissionInterface& ) const -> void
  {
    // The source itself has no runtime geometry. The level draws its marks.
  }
}  // namespace engine::game
