#include "chaingore/hud.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <span>
#include <string>

#include "chaingore/inventory.h"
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
    constexpr float victoryDuration = 1.65F;
  }  // namespace

  auto Hud::updateDamage( const Player& player ) -> void
  {
    const auto pulse = glm::smoothstep( 0.F, .86F, player.woundFlash() );
    m_wound.setColor( { .86F, .028F, .01F, .22F * pulse } );
  }

  auto Hud::drawDamage(
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    if ( m_wound.color().a > 0.F )
      m_wound.draw( renderer );
  }

  auto Hud::load( engine::game::AssetManagerInterface& assetManager ) -> void
  {
    m_inventoryOpen = false;
    m_fullMap = false;
    m_previousVelocity = {};
    for ( auto* tank : { &m_fuel, &m_oil } )
      tank->m_phase = tank->m_speed = tank->m_tilt = 0.F;
    for ( std::size_t i = 0; i < m_digits.size(); ++i )
      m_digits[ i ] =
          assetManager.loadTexture( "hud-digit-" + std::to_string( i ) );
    const auto hand = assetManager.loadTexture( "hud-hand-saw" );
    m_leftHand.setTexture( hand );
    m_rightHand.setTexture( hand );
    m_target.setTexture( assetManager.loadTexture( "hud-focus" ) );
    m_recoverKey.setTexture( assetManager.loadTexture( "hud-recover-key" ) );
    m_recoverPad.setTexture( assetManager.loadTexture( "hud-recover-pad" ) );
    m_pickup.setTexture( assetManager.loadTexture( "hud-pickup-saw" ) );
    m_padPickup.setTexture( assetManager.loadTexture( "hud-pickup-saw-pad" ) );
    m_padClose.setTexture( assetManager.loadTexture( "hud-close-pad" ) );
    m_boss.setTexture( assetManager.loadTexture( "hud-boss-ironjaw" ) );
    m_bossTrack.setColor( { .105F, .027F, .023F, 1 } );
    m_bossFill.setColor( { .83F, .075F, .025F, 1 } );
    m_wound.setDimensions( { 1, 1, 0 } );
    m_wound.setColor( {} );
    m_inventory.setTexture( assetManager.loadTexture( "hud-inventory" ) );
    m_goreNumber.load( assetManager );
    m_countTime = 1.F;
    m_bannerTime = 0.F;
    m_victoryTime = 0.F;
    m_pulse.setTexture( assetManager.loadTexture( "gore-star" ) );
    m_recovered.setTexture( assetManager.loadTexture( "hud-recovered" ) );
    m_victory.setTexture( assetManager.loadTexture( "hud-victory" ) );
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

  auto Hud::updateVictory( bool bossDefeated, float dt ) -> void
  {
    m_victoryTime =
        bossDefeated ? victoryDuration : std::max( 0.F, m_victoryTime - dt );
  }

  auto Hud::updateGore( std::uint32_t amount, bool recovered, float dt ) -> void
  {
    m_goreNumber.advance( amount, dt );
    m_countTime = amount ? 0.F : std::min( 1.F, m_countTime + dt );
    m_bannerTime = recovered ? 2.15F : std::max( 0.F, m_bannerTime - dt );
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

  auto Hud::layout( glm::vec2 viewport, const Player& player, Status status )
      -> void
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
    const auto plate = origin + scale * glm::vec2{ -191, 6 };
    place( m_gore, plate, { 188, 62 } );
    const float flash = 1.F - glm::smoothstep( .06F, .58F, m_countTime );
    const auto glow = glm::vec2{ 62.F + 52.F * flash };
    place( m_pulse, plate + scale * ( glm::vec2{ 33, 30 } - glow * .5F ),
           glow );
    m_pulse.setOpacity( flash * .89F );
    const float banner =
        glm::smoothstep( 0.F, .43F, m_bannerTime ) *
        ( 1.F - glm::smoothstep( 1.91F, 2.15F, m_bannerTime ) );
    m_recovered.setOpacity( banner );
    place( m_recovered,
           viewport * glm::vec2{ .5F, .31F } -
               scale * glm::vec2{ 400, 56 - 12 * ( 1.F - banner ) },
           { 800, 112 } );
    m_victory.setVisible( m_victoryTime > 0.F );
    if ( m_victory.isVisible() )
    {
      const float age = victoryDuration - m_victoryTime;
      const float enter = glm::smoothstep( 0.F, .24F, age );
      const float exit = 1.F - glm::smoothstep( 0.F, .34F, m_victoryTime );
      // Keep the text readable while the counter starts, then pull it past
      // the camera with a short, accelerating fade.
      const float zoom = .74F + .29F * enter + .08F * age + .32F * exit;
      const auto size = glm::vec2{ 720, 92 } * zoom;
      const auto centre = viewport * glm::vec2{ .5F, .245F };
      m_victory.setOpacity( enter * ( 1.F - exit * exit ) );
      place( m_victory, centre - size * ( .5F * scale ), size );
    }
    constexpr glm::vec2 pack{ 1100, 680 };
    auto packOrigin = ( viewport - pack * scale ) * .5F;
    // Keep the entire minimap clear on narrower viewports.
    packOrigin.x =
        std::min( packOrigin.x, viewport.x - ( pack.x + 308.F ) * scale );
    place( m_inventory, packOrigin, pack );
    m_padClose.setVisible( status.m_gamepad );
    place( m_padClose, packOrigin + scale * glm::vec2{ 454, 605 }, { 36, 34 } );
    const auto hasSaw = [ & ]( Hand slot ) -> bool
    {
      const auto* item = player.inventory().equipped( slot );
      return item && *item == Item::Chainsaw;
    };
    m_leftHand.setVisible( hasSaw( Hand::Left ) );
    m_rightHand.setVisible( hasSaw( Hand::Right ) );
    place( m_leftHand, packOrigin + scale * glm::vec2{ 102, 283 }, { 66, 66 } );
    place( m_rightHand, packOrigin + scale * glm::vec2{ 282, 283 },
           { 66, 66 } );
    m_chainsawIcon.setVisible( player.hasChainsaw() );
    m_pickup.setVisible( status.m_pickup && !status.m_gamepad );
    m_padPickup.setVisible( status.m_pickup && status.m_gamepad );
    place( status.m_gamepad ? m_padPickup : m_pickup,
           { viewport.x * .5F - 180 * scale, viewport.y - 267 * scale },
           { 360, 68 } );
    m_recoverKey.setVisible( status.m_recover && !status.m_gamepad );
    m_recoverPad.setVisible( status.m_recover && status.m_gamepad );
    place( status.m_gamepad ? m_recoverPad : m_recoverKey,
           { viewport.x * .5F - 22 * scale, viewport.y - 251 * scale },
           { 44, 44 } );
    m_target.setVisible( status.m_focus.has_value() );
    if ( status.m_focus )
      place( m_target, *status.m_focus * viewport - glm::vec2{ 17.F * scale },
             { 34, 34 } );
    m_boss.setVisible( status.m_boss.has_value() );
    if ( status.m_boss )
    {
      // Reserve room on either side for the vital signs and minimap.
      const float fit =
          std::min( 1.F, ( viewport.x / scale - 1100.F ) / 720.F );
      const glm::vec2 bossOrigin{ .5F * viewport.x - 360 * scale * fit,
                                  21 * scale };
      place( m_boss, bossOrigin, glm::vec2{ 720, 76 } * fit );
      const auto bar = bossOrigin + scale * fit * glm::vec2{ 29, 48 };
      place( m_bossTrack, bar, glm::vec2{ 662, 11 } * fit );
      place( m_bossFill, bar, glm::vec2{ 662 * *status.m_boss, 11 } * fit );
    }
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

    const float health = player.health().fraction();
    const float stamina = player.stamina();
    const glm::vec2 vitals{ 22 * scale, 68 };
    const auto top = vitals + scale * glm::vec2{ 54, 16 };
    const auto bottom = vitals + scale * glm::vec2{ 54, 41 };
    place( m_healthTrack, top, { 399, 17 } );
    place( m_staminaTrack, bottom, { 324, 11 } );
    place( m_healthFill, top, { 20 + 379 * health, 17 } );
    place( m_staminaFill, bottom, { 20 + 304 * stamina, 11 } );
    place( m_vitals, vitals, { 476, 74 } );
    const auto number = [ & ]( std::span< engine::game::Sprite > slots,
                               std::uint32_t value, glm::vec2 start,
                               float width ) -> void
    {
      std::size_t count = 1;
      for ( auto n = value; n >= 10; n /= 10 ) ++count;
      for ( std::size_t i = 0; i < slots.size(); ++i )
      {
        auto& glyph = slots[ i ];
        glyph.setVisible( i < count );
        if ( i >= count )
          continue;
        glyph.setTexture( m_digits[ value % 10 ] );
        value /= 10;
        const float h = width * 1.5F;
        place( glyph,
               start + scale * glm::vec2{ width * static_cast< float >( count -
                                                                        i - 1 ),
                                          -.5F * h },
               { width, h } );
      }
    };
    number( m_healthNumber,
            static_cast< std::uint32_t >( player.health().current() ),
            vitals + scale * glm::vec2{ 476, 24.5F }, 15 );
    number( m_staminaNumber,
            static_cast< std::uint32_t >( std::lround( 100 * stamina ) ),
            vitals + scale * glm::vec2{ 405, 46.5F }, 10 );
    m_goreNumber.layout( plate + scale * glm::vec2{ 60, 15 }, viewport, scale,
                         m_digits );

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

  auto Hud::toggleInventory() -> bool
  {
    m_fullMap = false;
    m_inventoryOpen = !m_inventoryOpen;
    return m_inventoryOpen;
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
    if ( m_target.isVisible() )
      m_target.draw( renderer );
    if ( m_boss.isVisible() )
    {
      m_bossTrack.draw( renderer );
      m_bossFill.draw( renderer );
      m_boss.draw( renderer );
    }
    m_healthTrack.draw( renderer );
    m_staminaTrack.draw( renderer );
    m_healthFill.draw( renderer );
    m_staminaFill.draw( renderer );
    m_vitals.draw( renderer );
    for ( const auto* digits : { &m_healthNumber, &m_staminaNumber } )
      for ( const auto& digit : *digits )
        if ( digit.isVisible() )
          digit.draw( renderer );
    m_console.draw( renderer );
    m_fuel.m_rim.draw( renderer );
    m_fuel.m_liquid.draw( renderer );
    m_oil.m_rim.draw( renderer );
    m_oil.m_liquid.draw( renderer );
    if ( m_chainsawIcon.isVisible() )
      m_chainsawIcon.draw( renderer );
    if ( m_recoverPad.isVisible() && !m_inventoryOpen )
      m_recoverPad.draw( renderer );
    if ( m_recoverKey.isVisible() && !m_inventoryOpen )
      m_recoverKey.draw( renderer );
    if ( m_pickup.isVisible() && !m_inventoryOpen )
      m_pickup.draw( renderer );
    if ( m_padPickup.isVisible() && !m_inventoryOpen )
      m_padPickup.draw( renderer );
    m_gore.draw( renderer );
    m_goreNumber.draw( renderer );
    if ( m_pulse.opacity() > 0 )
      m_pulse.draw( renderer );
    if ( !m_inventoryOpen && m_victory.isVisible() )
      m_victory.draw( renderer );
    if ( m_recovered.opacity() > 0 )
      m_recovered.draw( renderer );
    if ( m_inventoryOpen )
    {
      m_inventory.draw( renderer );
      if ( m_padClose.isVisible() )
        m_padClose.draw( renderer );
      if ( m_leftHand.isVisible() )
        m_leftHand.draw( renderer );
      if ( m_rightHand.isVisible() )
        m_rightHand.draw( renderer );
    }
  }
}  // namespace chaingore
