#include "engine/game/filled_area.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/draw_interface.h"
#include "engine/game/texture.h"

namespace engine::game
{
  namespace
  {
    auto validHeight( float value ) -> bool
    {
      return value >= 0.F && value <= 1.F;
    }
  }  // namespace

  auto FilledArea::setFill( float height ) -> void
  {
    if ( !validHeight( height ) )
      throw std::invalid_argument( "Expected a fill height in [0,1]" );
    m_surface.fill( height );
  }

  auto FilledArea::setSurface( const Surface& surface ) -> void
  {
    if ( !std::ranges::all_of( surface, validHeight ) )
      throw std::invalid_argument( "Expected surface heights in [0,1]" );
    m_surface = surface;
  }

  auto FilledArea::surface() const -> const Surface&
  {
    return m_surface;
  }

  auto FilledArea::setMask( std::shared_ptr< const Texture > mask ) -> void
  {
    m_mask = std::move( mask );
  }

  auto FilledArea::maskId() const -> AssetId
  {
    return m_mask ? m_mask->id() : AssetId::None;
  }

  auto FilledArea::draw( DrawInterface& renderer ) const -> void
  {
    renderer.pushFilledArea( *this );
  }
}  // namespace engine::game
