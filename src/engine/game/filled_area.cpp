#include "engine/game/filled_area.h"

#include <algorithm>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/render_submission_interface.h"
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

  auto FilledArea::setColor( glm::vec4 color ) -> void
  {
    m_color = color;
  }

  auto FilledArea::color() const -> glm::vec4
  {
    return m_color;
  }

  auto FilledArea::setTexture( std::shared_ptr< const Texture > texture )
      -> void
  {
    m_texture = std::move( texture );
  }

  auto FilledArea::textureId() const -> AssetId
  {
    return m_texture ? m_texture->id() : AssetId::None;
  }

  auto FilledArea::setMask( std::shared_ptr< const Texture > mask ) -> void
  {
    m_mask = std::move( mask );
  }

  auto FilledArea::maskId() const -> AssetId
  {
    return m_mask ? m_mask->id() : AssetId::None;
  }

  auto FilledArea::update( double ) -> void
  {
  }

  auto FilledArea::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushFilledArea( this );
  }
}  // namespace engine::game
