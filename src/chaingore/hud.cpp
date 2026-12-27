#include "chaingore/hud.h"

#include <algorithm>
#include <glm/ext/vector_float2.hpp>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity.h"
#include "engine/game/render_submission_interface.h"

namespace chaingore
{
  auto Hud::load( engine::game::AssetManagerInterface& assetManager ) -> void
  {
    m_vitals.setTexture( assetManager.loadTexture( "hud-vitals" ) );
    m_console.setTexture( assetManager.loadTexture( "hud-console" ) );
    m_chainsawIcon.setTexture( assetManager.loadTexture( "hud-chainsaw" ) );
    m_healthTrack.setColor( { 0.11F, 0.045F, 0.031F, 1.0F } );
    m_staminaTrack.setColor( { 0.055F, 0.069F, 0.033F, 1.0F } );
    m_healthFill.setColor( { 0.91F, 0.078F, 0.038F, 1.0F } );
    m_staminaFill.setColor( { 0.42F, 0.78F, 0.18F, 1.0F } );
  }

  auto Hud::layout( glm::vec2 viewport ) -> void
  {
    if ( viewport.x <= 0 || viewport.y <= 0 )
      return;

    const float scale = std::min( viewport.x / 1600.0F, viewport.y / 1080.0F );
    const auto place = [ viewport, scale ]( engine::game::Entity& item,
                                            glm::vec2 origin,
                                            glm::vec2 size ) -> void
    {
      item.setPosition( { origin / viewport, 0.0F } );
      item.setDimensions( { scale * size / viewport, 0.0F } );
    };

    // Preview values. The first 20 design pixels sit under the skull.
    constexpr float health = 0.86F;
    constexpr float stamina = 0.68F;
    const glm::vec2 vitals{ 22 * scale, 68 };
    const auto top = vitals + scale * glm::vec2{ 54, 16 };
    const auto bottom = vitals + scale * glm::vec2{ 54, 41 };
    place( m_healthTrack, top, { 399, 17 } );
    place( m_staminaTrack, bottom, { 324, 11 } );
    place( m_healthFill, top, { 20 + 379 * health, 17 } );
    place( m_staminaFill, bottom, { 20 + 304 * stamina, 11 } );
    place( m_vitals, vitals, { 476, 74 } );

    const glm::vec2 panel{ viewport.x * 0.5F - 480 * scale,
                           viewport.y - 175 * scale };
    place( m_console, panel, { 960, 164 } );
    place( m_chainsawIcon, panel + scale * glm::vec2{ 328, 74 }, { 64, 54 } );
  }

  auto Hud::draw( engine::game::RenderSubmissionInterface& renderer ) const
      -> void
  {
    m_healthTrack.draw( renderer );
    m_staminaTrack.draw( renderer );
    m_healthFill.draw( renderer );
    m_staminaFill.draw( renderer );
    m_vitals.draw( renderer );
    m_console.draw( renderer );
    m_chainsawIcon.draw( renderer );
  }
}  // namespace chaingore
