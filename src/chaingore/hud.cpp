#include "hud.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <string>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/camera.h"
#include "engine/game/draw_interface.h"
#include "engine/game/level.h"
#include "game_level.h"
#include "player.h"
#include "soul_flow.h"

namespace chaingore
{
  using engine::game::DrawInterface;
  using glm::vec2;

  Hud::Hud( engine::game::AssetManagerInterface& assets )
  {
    const auto image = [ &assets ]( Sprite& sprite, const char* name ) -> void
    {
      sprite.setTexture( assets.loadTexture( name ) );
    };
    image( m_victory, "hud-victory" );
    image( m_death, "hud-defeat" );
    image( m_retry, "hud-retry" );
    image( m_recovered, "hud-recovered" );
    image( m_vitals, "hud-vitals" );
    image( m_panel, "hud-console" );
    image( m_tool, "hud-chainsaw" );
    image( m_pack, "hud-inventory" );
    image( m_boss, "hud-boss-ironjaw" );
    image( m_pulse, "gore-star" );
    image( m_gore, "hud-gore" );
    image( m_take, "hud-pickup-saw" );
    image( m_padTake, "hud-pickup-saw-pad" );
    image( m_find, "hud-recover-key" );
    image( m_padFind, "hud-recover-pad" );
    image( m_focus, "hud-focus" );
    image( m_frame, "hud-map-frame" );
    image( m_arrow, "hud-map-arrow" );
    image( m_closePad, "hud-close-pad" );
    for ( auto& hand : m_hands ) image( hand, "hud-hand-saw" );
    for ( std::size_t n = 0; n < m_numbers.size(); ++n )
      m_numbers[ n ] = assets.loadTexture( "hud-digit-" + std::to_string( n ) );
    m_fuel.setTexture( assets.loadTexture( "hud-fuel" ) );
    m_oil.setTexture( assets.loadTexture( "hud-oil" ) );
    m_health.m_fill.setColor( { .82F, .046F, .02F, 1 } );
    m_stamina.m_fill.setColor( { .37F, .71F, .17F, 1 } );
    m_enemy.m_fill.setColor( { .88F, .09F, .02F, 1 } );
    m_wound.setDimensions( { 1, 1 } );
    m_levelTitle.setColor( { 1.F, .92F, .77F, 1.F } );
    m_titleShadow.setColor( { .04F, .025F, .01F, .9F } );
    m_titleRule.setColor( { .86F, .58F, .29F, 1.F } );
  }

  auto Hud::showLevelTitle( const std::string& name ) -> void
  {
    m_levelTitle.setText( name );
    m_titleShadow.setText( name );
    m_titleTime = 0.F;
  }

  auto Hud::place( engine::game::Rectangle& item, vec2 origin, vec2 size ) const
      -> void
  {
    item.setPosition( origin / m_area );
    item.setDimensions( size / m_area );
  }

  auto Hud::meter( Bar& bar, vec2 position, vec2 size, float fraction ) const
      -> void
  {
    bar.m_track.setColor( { .07F, .035F, .025F, 1 } );
    place( bar.m_track, position, size );
    size.x *= std::clamp( fraction, 0.F, 1.F );
    place( bar.m_fill, position, size );
  }

  auto Hud::counter( unsigned amount, vec2 origin ) -> void
  {
    place( m_gore, origin, { 188, 62 } );
    for ( std::size_t i = 0; i < m_digits.size(); ++i )
    {
      auto& digit = m_digits[ i ];
      digit.setVisible( i < 4 || amount > 0 );
      if ( !digit.isVisible() )
        continue;
      digit.setTexture( m_numbers[ amount % 10 ] );
      place( digit,
             origin + vec2{ 141.F - 24.F * static_cast< float >( i ), 16 },
             { 21, 31 } );
      amount /= 10;
    }
  }

  auto Hud::compass( const GameLevel& game, const SoulFlow& souls ) -> void
  {
    const bool full = m_screen == Screen::Map;
    const auto side = full ? .90F * std::min( m_area.x, m_area.y ) : 284.F;
    const auto origin = full ? .5F * ( m_area - vec2{ side } )
                             : vec2{ m_area.x - side - 16.F, 16 };
    const auto point = game.position();
    const vec2 here{ point.x, point.z };
    const auto centre = full ? game.mapCentre() : here;
    const auto width = full ? game.mapWidth() : 48.F;
    m_chart = engine::game::CameraView::orthographic(
        { centre.x, 100, centre.y }, { centre.x, 0, centre.y }, { 0, 0, -1 },
        width );
    place( m_frame, origin, vec2{ side } );
    const auto marker = full ? 42.F : 32.F;
    place( m_arrow,
           origin + vec2{ ( side - marker ) * .5F } +
               ( here - centre ) * ( side / width ),
           vec2{ marker } );
    m_arrow.setRotation( game.heading() );
    const auto plate = origin + vec2{ -191, 6 };
    counter( souls.displayed(), plate );
    const vec2 glow{ 62.F + 52.F * souls.flash() };
    place( m_pulse, plate + vec2{ 33, 30 } - .5F * glow, glow );
    m_pulse.setOpacity( .89F * souls.flash() );
  }

  auto Hud::tanks( const GameLevel& game, float dt ) -> void
  {
    const auto position = game.position();
    const vec2 here{ position.x, position.z };
    const auto speed = dt > 0.F && m_elapsed > 0.F
                           ? glm::distance( here, m_previousPosition ) / dt
                           : 0.F;
    m_previousPosition = here;
    m_elapsed += dt;
    const auto motion =
        std::min( speed / 4.F, 1.F ) + ( game.player().m_cutting ? 1.F : 0.F );
    m_slosh += ( motion - m_slosh ) * ( 1.F - std::exp( -8.F * dt ) );

    // Preview only. Running and cutting tilt the surface without consuming
    // fuel.
    const auto wave = [ this ]( engine::game::FilledArea& tank, float level,
                                float frequency, float response ) -> void
    {
      engine::game::FilledArea::Surface surface;
      const auto phase = m_elapsed * frequency;
      const auto tilt = response * m_slosh * std::sin( phase );
      for ( std::size_t i = 0; i < surface.size(); ++i )
      {
        const auto x = 2.F * static_cast< float >( i ) /
                           static_cast< float >( surface.size() - 1 ) -
                       1.F;
        surface[ i ] =
            level + tilt * x +
            ( .006F + .004F * m_slosh ) * std::sin( 5.F * x - phase );
      }
      tank.setSurface( surface );
    };
    wave( m_fuel, .68F, 11.F, .015F );
    wave( m_oil, .55F, 7.F, .009F );
  }

  auto Hud::layout( vec2 viewport, Screen screen, bool pad,
                    const GameLevel& game, const SoulFlow& souls, float dt,
                    float deathTime ) -> void
  {
    if ( souls.recovered() )
      m_notice = 2.15F;
    m_screen = screen;
    m_pad = pad;
    if ( std::ranges::find( game.feedback(), Effect::Wound, &Cue::m_effect ) !=
         game.feedback().end() )
      m_woundPulse = 1.F;
    else
      m_woundPulse = std::max( 0.F, m_woundPulse - 3.2F * dt );
    const auto redness = glm::smoothstep( 0.F, .86F, m_woundPulse );
    m_wound.setColor( { .86F, .028F, .01F, .22F * redness } );
    tanks( game, dt );
    if ( viewport.x <= 0 || viewport.y <= 0 )
      viewport = { 1600, 900 };
    const float scale = std::min( viewport.x / 1600.F, viewport.y / 1080.F );
    m_area = viewport / scale;
    const auto centre = m_area * .5F;
    if ( !m_levelTitle.text().empty() && m_titleTime < 3.5F )
    {
      m_titleTime += dt;
      const auto opacity = glm::smoothstep( 0.F, .5F, m_titleTime ) *
                           ( 1.F - glm::smoothstep( 2.3F, 3.5F, m_titleTime ) );
      const vec2 origin{ 70.F, m_area.y - 340.F };
      const vec2 size{ m_area.x - 140.F, 64.F };
      place( m_titleShadow, origin + vec2{ 2, 3 }, size );
      place( m_levelTitle, origin, size );
      place( m_titleRule, origin + vec2{ 2, 74 }, { 112, 2 } );
      m_titleShadow.setOpacity( opacity );
      m_levelTitle.setOpacity( opacity );
      m_titleRule.setOpacity( opacity );
    }
    const auto banner = [ & ]( Sprite& item, vec2 size, float y ) -> void
    {
      place( item, { centre.x - size.x * .5F, y }, size );
    };
    place( m_shade, {}, m_area );
    if ( screen == Screen::Defeat )
    {
      const auto veil = glm::smoothstep( .15F, 1.52F, deathTime );
      m_shade.setColor( { .039F, .038F, .04F, .84F * veil } );
      banner( m_death, { 1020, 190 }, .47F * m_area.y - 95.F );
      banner( m_retry, { 720, 44 }, .62F * m_area.y - 22.F );
      m_death.setOpacity( glm::smoothstep( .55F, 1.37F, deathTime ) );
      m_retry.setOpacity(
          glm::smoothstep( 0.F, .42F, deathTime - retryDelaySeconds ) );
      return;
    }
    compass( game, souls );
    if ( screen == Screen::Map )
      return;
    const auto& player = game.player();
    const auto target = game.focusTarget();
    m_focus.setVisible( target != 0 );
    if ( target )
    {
      const auto& level = game.world().activeLevel();
      m_focus.setDimensions( vec2{ 34.F } / m_area );
      m_focus.setWorldAnchor(
          level.previousState( target ).m_transform.m_position,
          level.state( target ).m_transform.m_position );
    }
    const vec2 life{ 22, std::max( 20.F, 68.F / scale ) };
    // The skull covers the left part of both tracks. Scale the fill over
    // the visible span so a low reading still has a visible segment.
    meter( m_health, life + vec2{ 73, 16 }, { 380, 17 },
           static_cast< float >( player.m_health ) / 100.F );
    const auto staminaOrigin = life + vec2{ 73, 46 };
    constexpr vec2 staminaSize{ 305, 11 };
    meter( m_stamina, staminaOrigin, staminaSize,
           player.m_stamina / PlayerStatus::maxStamina );
    place( m_vitals, life, { 476, 74 } );
    const auto number = [ & ]( auto& digits, int value, vec2 start,
                               float width ) -> void
    {
      const int count = value >= 100 ? 3 : value >= 10 ? 2 : 1;
      int remaining = count;
      for ( auto& glyph : digits )
      {
        glyph.setVisible( remaining > 0 );
        if ( remaining <= 0 )
          continue;
        glyph.setTexture(
            m_numbers.at( static_cast< std::size_t >( value % 10 ) ) );
        value /= 10;
        --remaining;
        place( glyph,
               start + width * vec2{ static_cast< float >( remaining ), -.75F },
               { width, width * 1.5F } );
      }
    };
    number( m_healthDigits, player.m_health, life + vec2{ 476, 24.5F }, 15.F );
    number( m_staminaDigits,
            static_cast< int >( std::round( 100.F * player.m_stamina ) ),
            { life.x + 405.F, staminaOrigin.y + staminaSize.y * .5F }, 10.F );
    const auto tool = vec2{ centre.x - 480, m_area.y - 175 };
    place( m_panel, tool, { 960, 164 } );
    place( m_tool, tool + vec2{ 328, 74 }, { 64, 54 } );
    m_tool.setVisible( player.m_hasSaw );
    m_tool.setOpacity( player.m_equipped ? 1.F : .54F );
    place( m_fuel, tool + vec2{ 123, 53 }, { 106, 83 } );
    place( m_oil, tool + vec2{ 731, 53 }, { 106, 83 } );
    const auto bossOrigin = vec2{ centre.x - 310, 18 };
    place( m_boss, bossOrigin, { 620, 65.45F } );
    meter( m_enemy, bossOrigin + vec2{ 25, 41.4F }, { 570, 9.5F },
           game.bossHealth() );
    m_boss.setVisible( game.bossEngaged() && game.bossHealth() > 0.F );
    m_victoryTime =
        game.hasBoss() && game.bossHealth() <= 0.F ? m_victoryTime + dt : 0.F;
    m_victory.setVisible( m_victoryTime > 0.F && m_victoryTime < 5.F );
    m_victory.setOpacity( std::clamp( 5.F - m_victoryTime, 0.F, 1.F ) );
    banner( m_victory, { 720, 92 }, 110.F );
    const auto recover = game.canRecover();
    auto& find = pad ? m_padFind : m_find;
    find.setVisible( recover );
    banner( find, { 56, 56 }, m_area.y - 266 );
    auto& take = pad ? m_padTake : m_take;
    take.setVisible( !recover && game.pickupReady() );
    banner( take, { 360, 68 }, m_area.y - 266 );
    m_notice = std::max( 0.F, m_notice - dt );
    m_recovered.setVisible( m_notice > 0.F );
    banner( m_recovered, { 800, 112 }, m_area.y - 394 );
    if ( screen == Screen::Inventory )
    {
      m_shade.setColor( { 0, 0, 0, .62F } );
      const auto origin = centre - vec2{ 550, 340 };
      place( m_pack, origin, { 1100, 680 } );
      place( m_closePad, origin + vec2{ 454, 605 }, { 36, 34 } );
      for ( std::size_t i = 0; i < m_hands.size(); ++i )
      {
        m_hands[ i ].setVisible( player.m_hasSaw );
        place( m_hands[ i ],
               origin + vec2{ 102.F + 180.F * static_cast< float >( i ), 283 },
               { 66, 66 } );
      }
    }
  }

  auto Hud::drawMap( DrawInterface& renderer, const GameLevel& game ) const
      -> void
  {
    const vec2 where{ m_frame.position() }, size{ m_frame.dimensions() };
    const auto mapView = m_chart.projectionMatrix( 1.F ) * m_chart.viewMatrix();
    if ( m_screen == Screen::Map )
    {
      const auto request = renderer.beginOverview( m_chart, { where, size } );
      if ( request != DrawInterface::Overview::Cached )
        game.world().draw( renderer, mapView );
      if ( request == DrawInterface::Overview::Unavailable )
        return;
    }
    else
    {
      const auto margin = size * .078125F;
      if ( !renderer.beginInset( m_chart,
                                 { where + margin, size - margin * 2.F } ) )
        return;
      game.world().draw( renderer, mapView );
      renderer.endInset();
      m_frame.draw( renderer );
    }
    m_arrow.draw( renderer );
  }

  auto Hud::draw( DrawInterface& renderer ) const -> void
  {
    drawContents( renderer );
    if ( m_woundPulse > 0.F )
      m_wound.draw( renderer );
  }

  auto Hud::drawContents( DrawInterface& renderer ) const -> void
  {
    const auto show = [ & ]( const Sprite& image ) -> void
    {
      if ( image.isVisible() )
        image.draw( renderer );
    };
    const auto bar = [ & ]( const Bar& gauge ) -> void
    {
      gauge.m_track.draw( renderer );
      gauge.m_fill.draw( renderer );
    };
    switch ( m_screen )
    {
      case Screen::Defeat:
        m_shade.draw( renderer );
        show( m_death );
        show( m_retry );
        return;
      case Screen::Map:
        return;
      case Screen::Inventory:
        m_shade.draw( renderer );
        show( m_pack );
        if ( m_pad )
          show( m_closePad );
        for ( const auto& hand : m_hands ) show( hand );
        return;
      case Screen::Play:
        break;
    }
    bar( m_health );
    bar( m_stamina );
    show( m_focus );
    show( m_vitals );
    for ( const auto& digit : m_healthDigits ) show( digit );
    for ( const auto& digit : m_staminaDigits ) show( digit );
    if ( m_boss.isVisible() )
    {
      bar( m_enemy );
      show( m_boss );
    }
    show( m_gore );
    show( m_pulse );
    for ( const auto& glyph : m_digits ) show( glyph );
    show( m_panel );
    m_fuel.draw( renderer );
    m_oil.draw( renderer );
    show( m_tool );
    show( m_pad ? m_padTake : m_take );
    show( m_pad ? m_padFind : m_find );
    show( m_victory );
    show( m_recovered );
    if ( !m_levelTitle.text().empty() && m_levelTitle.opacity() > 0.F )
    {
      m_titleShadow.draw( renderer );
      m_levelTitle.draw( renderer );
      m_titleRule.draw( renderer );
    }
  }
}  // namespace chaingore
