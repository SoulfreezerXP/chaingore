#include "chaingore/defeat_screen.h"

#include <algorithm>
#include <glm/common.hpp>
#include <glm/ext/vector_float2.hpp>

#include "engine/game/asset_manager_interface.h"

namespace chaingore
{
  DefeatScreen::DefeatScreen( engine::game::AssetManagerInterface& assets )
  {
    m_veil.setDimensions( { 1, 1, 0 } );
    m_title.setTexture( assets.loadTexture( "hud-defeat" ) );
    m_retry.setTexture( assets.loadTexture( "hud-retry" ) );
  }
  auto DefeatScreen::update( glm::vec2 viewport, float dt ) -> void
  {
    m_elapsed += dt;
    if ( viewport.x <= 0 || viewport.y <= 0 )
      return;
    const float scale = std::min( viewport.x / 1600.F, viewport.y / 1080.F );
    const auto fade = glm::smoothstep( .15F, 1.52F, m_elapsed );
    m_veil.setColor( { .039F, .038F, .04F, .84F * fade } );
    const auto place = [ & ]( engine::game::Sprite& item, glm::vec2 size,
                              float y, float opacity ) -> void
    {
      const auto extent = size * scale / viewport;
      item.setPosition( { glm::vec2{ .5F, y } - .5F * extent, 0 } );
      item.setDimensions( { extent, 0 } );
      item.setOpacity( opacity );
    };
    place( m_title, { 1020, 190 }, .47F,
           glm::smoothstep( .55F, 1.37F, m_elapsed ) );
    place( m_retry, { 720, 44 }, .62F,
           glm::smoothstep( 1.48F, 1.9F, m_elapsed ) );
  }
  auto DefeatScreen::draw(
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    m_veil.draw( renderer );
    m_title.draw( renderer );
    m_retry.draw( renderer );
  }
}  // namespace chaingore
