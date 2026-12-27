#include "chaingore/hud.h"

#include <algorithm>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <numbers>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game/world.h"

namespace chaingore
{
  auto Hud::load( engine::game::AssetManagerInterface& assetManager ) -> void
  {
    m_mapFrame.setTexture( assetManager.loadTexture( "hud-map-frame" ) );
    m_mapArrow.setTexture( assetManager.loadTexture( "hud-map-arrow" ) );
    constexpr float pi = std::numbers::pi_v< float >;
    m_mapCamera.setRotation( { pi * .5F, pi, 0 } );
    m_vitals.setTexture( assetManager.loadTexture( "hud-vitals" ) );
    m_console.setTexture( assetManager.loadTexture( "hud-console" ) );
    m_chainsawIcon.setTexture( assetManager.loadTexture( "hud-chainsaw" ) );
    m_healthTrack.setColor( { 0.11F, 0.045F, 0.031F, 1.0F } );
    m_staminaTrack.setColor( { 0.055F, 0.069F, 0.033F, 1.0F } );
    m_healthFill.setColor( { 0.91F, 0.078F, 0.038F, 1.0F } );
    m_staminaFill.setColor( { 0.42F, 0.78F, 0.18F, 1.0F } );
  }

  auto Hud::layout( glm::vec2 viewport, float stamina,
                    const engine::game::Entity& player ) -> void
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

    const float side =
        m_fullMap ? .90F * std::min( viewport.x, viewport.y ) : 284.F * scale;
    const auto origin =
        m_fullMap ? ( viewport - glm::vec2{ side } ) * .5F
                  : glm::vec2{ viewport.x - side - 16.F * scale, 16.F * scale };
    place( m_mapFrame, origin, glm::vec2{ side / scale } );
    const auto pos = player.position();
    const glm::vec2 playerXZ{ pos.x, pos.z };
    const auto centre = m_fullMap ? glm::vec2{ 150.F } : playerXZ;
    const float span = m_fullMap ? 300.F : 48.F;
    m_mapCamera.setZoom( 11.F / span );
    m_mapCamera.setPosition( { centre.x, 100.F, centre.y } );
    const auto location = origin + glm::vec2{ side * .5F } +
                          ( playerXZ - centre ) * ( side / span );
    const float arrowSize = m_fullMap ? 42.F : 32.F;
    place( m_mapArrow, location - glm::vec2{ arrowSize * .5F * scale },
           glm::vec2{ arrowSize } );
    m_mapArrow.setRotation(
        { 0, 0, std::numbers::pi_v< float > - player.rotation().y } );

    // Health is a preview. Both bars start 20 pixels under the skull.
    constexpr float health = 0.86F;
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

  auto Hud::toggleMap() -> void
  {
    m_fullMap = !m_fullMap;
  }

  auto Hud::drawOverview( engine::game::RenderSubmissionInterface& renderer,
                          const engine::game::World& world ) const -> bool
  {
    if ( !m_fullMap )
      return false;
    using Overview = engine::game::RenderSubmissionInterface::Overview;
    const auto request = renderer.beginOverview(
        m_mapCamera, { glm::vec2{ m_mapFrame.position() },
                       glm::vec2{ m_mapFrame.dimensions() } } );
    if ( request == Overview::Unavailable )
      return false;
    if ( request == Overview::RequestModels )
      world.draw( renderer, &m_mapCamera, 1.F );
    m_mapArrow.draw( renderer );
    return true;
  }

  auto Hud::draw( engine::game::RenderSubmissionInterface& renderer,
                  const engine::game::World& world ) const -> void
  {
    const glm::vec2 size{ m_mapFrame.dimensions() };
    const glm::vec2 origin{ m_mapFrame.position() };
    const bool visible =
        !m_fullMap && size.x > 0 &&
        renderer.beginInset( m_mapCamera, { origin + size * ( 20.F / 256.F ),
                                            size * ( 216.F / 256.F ) } );
    if ( visible )
    {
      world.draw( renderer, &m_mapCamera, 1.F );
      renderer.endInset();
      m_mapFrame.draw( renderer );
      m_mapArrow.draw( renderer );
    }
    m_healthTrack.draw( renderer );
    m_staminaTrack.draw( renderer );
    m_healthFill.draw( renderer );
    m_staminaFill.draw( renderer );
    m_vitals.draw( renderer );
    m_console.draw( renderer );
    m_chainsawIcon.draw( renderer );
  }
}  // namespace chaingore
