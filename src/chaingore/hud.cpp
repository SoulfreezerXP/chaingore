#include "chaingore/hud.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <numbers>

#include "chaingore/player.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/entity.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game/world.h"

namespace chaingore
{
  namespace
  {
    constexpr float fuelPreview = .68F;
    constexpr float oilPreview = .55F;
  }  // namespace

  auto Hud::load( engine::game::AssetManagerInterface& assetManager ) -> void
  {
    m_inventory.setTexture( assetManager.loadTexture( "hud-inventory" ) );
    m_gore.setTexture( assetManager.loadTexture( "hud-gore" ) );
    m_mapFrame.setTexture( assetManager.loadTexture( "hud-map-frame" ) );
    m_mapArrow.setTexture( assetManager.loadTexture( "hud-map-arrow" ) );
    constexpr float pi = std::numbers::pi_v< float >;
    m_mapCamera.setRotation( { pi * .5F, pi, 0 } );
    m_vitals.setTexture( assetManager.loadTexture( "hud-vitals" ) );
    m_console.setTexture( assetManager.loadTexture( "hud-console" ) );
    const auto fuel = assetManager.loadTexture( "hud-fuel" );
    m_fuel.m_liquid.setTexture( fuel );
    m_fuel.m_rim.setMask( fuel );
    m_fuel.m_rim.setColor( { 1.F, .65F, .36F, 1.F } );
    const auto oil = assetManager.loadTexture( "hud-oil" );
    m_oil.m_liquid.setTexture( oil );
    m_oil.m_rim.setMask( oil );
    m_oil.m_rim.setColor( { 1.F, .92F, .55F, 1.F } );
    m_fuel.m_level = fuelPreview;
    m_oil.m_level = oilPreview;
    m_chainsawIcon.setTexture( assetManager.loadTexture( "hud-chainsaw" ) );
    m_healthTrack.setColor( { 0.11F, 0.045F, 0.031F, 1.0F } );
    m_staminaTrack.setColor( { 0.055F, 0.069F, 0.033F, 1.0F } );
    m_healthFill.setColor( { 0.91F, 0.078F, 0.038F, 1.0F } );
    m_staminaFill.setColor( { 0.42F, 0.78F, 0.18F, 1.0F } );
  }

  auto Hud::updateTanks( double deltaTime, const Player& player,
                         const engine::game::Camera& camera ) -> void
  {
    const auto dt = static_cast< float >( deltaTime );
    const auto motion = player.velocity();
    // Project the change of velocity, so rotating the camera alone
    // cannot cause a splash. Ground input uses forward (-Z) as positive.
    const glm::vec2 velocity{ motion.x, -motion.z };
    const auto right = camera.screenToGroundDirection( { 1, 0 } );
    const float impulse = std::clamp(
        glm::dot( velocity - m_previousVelocity, right ), -4.F, 4.F );
    m_previousVelocity = velocity;
    const float gait = std::min( 1.F, std::hypot( motion.x, motion.z ) * .25F );
    const bool cutting = player.isSwinging();

    // Presentation preview only. Nothing here changes the motor or inventory.
    const auto advance = [ & ]( Tank& tank, float rest, float drainRate,
                                float refillSeconds, float frequency,
                                float drag, float response ) -> void
    {
      if ( cutting )
        tank.m_level = std::max( 0.F, tank.m_level - drainRate * dt );
      else
        tank.m_level =
            std::min( rest, tank.m_level + rest * dt / refillSeconds );

      // A horizontal impulse excites the free surface. The two fluids
      // settle at different rates. Integrate in bounded steps after pauses.
      tank.m_speed -= impulse * .54F;
      float remaining = std::min( dt, .25F );
      while ( remaining > 0.F )
      {
        const float step = std::min( remaining, .01F );
        tank.m_phase = std::fmod( tank.m_phase + step * frequency,
                                  2.F * std::numbers::pi_v< float > );
        const float drive = ( gait * .04F + ( cutting ? .07F : 0.F ) ) *
                            std::sin( tank.m_phase );
        tank.m_speed += ( ( drive - tank.m_tilt ) * frequency * frequency -
                          drag * tank.m_speed ) *
                        step;
        tank.m_tilt += tank.m_speed * step;
        remaining -= step;
      }

      engine::game::FilledArea::Surface surface{};
      const float depth = std::min( tank.m_level, 1.F - tank.m_level );
      const float amplitude = std::min( 1.F, depth * 5.F );
      for ( std::size_t i = 0; i < surface.size(); ++i )
      {
        const float x = 2.F * static_cast< float >( i ) /
                            static_cast< float >( surface.size() - 1 ) -
                        1.F;
        const float wave =
            ( .009F + .021F * gait + .018F * std::abs( tank.m_speed ) ) *
            std::sin( 5.F * x - tank.m_phase );
        surface[ i ] = std::clamp(
            tank.m_level + amplitude * response * ( tank.m_tilt * x + wave ),
            0.F, 1.F );
      }
      tank.m_liquid.setSurface( surface );
      for ( auto& height : surface )
        height = std::min( 1.F, height + .031F * amplitude );
      tank.m_rim.setSurface( surface );
    };
    advance( m_fuel, fuelPreview, .18F, 4.F, 11.F, 4.F, .25F );
    advance( m_oil, oilPreview, .105F, 9.F, 7.F, 6.F, 1.F / 6.F );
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
    place( m_gore, origin + scale * glm::vec2{ -191, 6 }, { 188, 62 } );
    constexpr glm::vec2 pack{ 1100, 680 };
    auto packOrigin = ( viewport - pack * scale ) * .5F;
    // Keep the entire minimap clear on narrower viewports.
    packOrigin.x =
        std::min( packOrigin.x, viewport.x - ( pack.x + 308.F ) * scale );
    place( m_inventory, packOrigin, pack );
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
    const auto positionTank = [ & ]( Tank& tank, float x ) -> void
    {
      const auto topLeft = panel + scale * glm::vec2{ x, 53 };
      place( tank.m_rim, topLeft, { 106, 83 } );
      place( tank.m_liquid, topLeft, { 106, 83 } );
    };
    positionTank( m_fuel, 123 );
    positionTank( m_oil, 731 );
    place( m_chainsawIcon, panel + scale * glm::vec2{ 328, 74 }, { 64, 54 } );
  }

  auto Hud::toggleMap() -> void
  {
    m_inventoryOpen = false;
    m_fullMap = !m_fullMap;
  }

  auto Hud::toggleInventory() -> void
  {
    m_fullMap = false;
    m_inventoryOpen = !m_inventoryOpen;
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
    m_fuel.m_rim.draw( renderer );
    m_fuel.m_liquid.draw( renderer );
    m_oil.m_rim.draw( renderer );
    m_oil.m_liquid.draw( renderer );
    m_chainsawIcon.draw( renderer );
    m_gore.draw( renderer );
    if ( m_inventoryOpen )
      m_inventory.draw( renderer );
  }
}  // namespace chaingore
