#include "chaingore.h"

#include <algorithm>
#include <memory>

#include "engine/game/draw_interface.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/event.h"
#include "engine/game/game_interface.h"
#include "game_level.h"
#include "hud.h"
#include "level_loader.h"
#include "player.h"
#include "player_controls.h"
#include "soundscape.h"
#include "start_screen.h"

namespace chaingore
{
  using engine::game::EngineToolsInterface;
  using engine::game::MouseMode;

  auto ChainGore::initialize( EngineToolsInterface& tools ) -> void
  {
    m_title =
        std::make_unique< StartScreen >( tools.assetManager(), m_levelFolder );
  }

  auto ChainGore::advanceLoading( EngineToolsInterface& tools, float dt )
      -> void
  {
    const auto viewport = tools.viewportDimensions();
    auto& assets = tools.assetManager();
    switch ( m_loadStage )
    {
      case LoadStage::Idle:
        return;
      case LoadStage::MenuFade:
      {
        // Let the browser repaint the resized window before loading assets.
        constexpr float fade = .16F;
        m_fadeTime += dt;
        m_title->layout( viewport );
        if ( m_fadeTime < fade )
          m_title->setControlOpacity( 1.F - m_fadeTime / fade );
        else
          m_loadStage = LoadStage::Sound;
        return;
      }
      case LoadStage::Sound:
        if ( !m_audio )
        {
          m_definition = loadLevel( m_title->selectedFolder() );
          m_audio = std::make_unique< Soundscape >( assets, tools.soundEngine(),
                                                    m_definition );
        }
        m_audio->start();
        m_title->layout( viewport, 1.F / 3.F );
        m_loadStage = LoadStage::Interface;
        return;
      case LoadStage::Interface:
        if ( !m_hud )
          m_hud = std::make_unique< Hud >( assets );
        m_title->layout( viewport, 2.F / 3.F );
        m_loadStage = LoadStage::Level;
        return;
      case LoadStage::Level:
        m_level = std::make_unique< GameLevel >( assets, m_definition, m_lost );
        m_audio->bindActors( *m_level );
        m_screen = Screen::Play;
        m_deathTime = 0;
        m_title->layout( viewport, 1.F );
        m_fadeTime = 0;
        m_loadStage = LoadStage::SceneFade;
        return;
      case LoadStage::SceneFade:
        // Keep the first scene upload and the settling camera behind the title.
        constexpr float hold = .30F, fade = .35F;
        m_fadeTime += dt;
        const auto opacity =
            1.F - std::clamp( ( m_fadeTime - hold ) / fade, 0.F, 1.F );
        m_title->layout( viewport, 1.F, opacity );
        if ( opacity == 0.F )
        {
          m_loadStage = LoadStage::Idle;
          m_hud->showLevelTitle( m_definition.m_name );
        }
        return;
    }
  }

  auto ChainGore::play( double dt, PlayerInput input, float aspect ) -> void
  {
    const auto previous = m_screen;
    if ( m_level->player().m_health )
    {
      if ( input.m_back && m_screen != Screen::Play )
        m_screen = Screen::Play;
      else if ( input.m_map )
        m_screen = m_screen == Screen::Map ? Screen::Play : Screen::Map;
      else if ( input.m_inventory )
        m_screen =
            m_screen == Screen::Inventory ? Screen::Play : Screen::Inventory;
    }
    if ( previous != m_screen )
      m_controls.suspend();
    if ( ( previous == Screen::Inventory ) !=
         ( m_screen == Screen::Inventory ) )
      m_audio->inventory( m_screen == Screen::Inventory );
    if ( m_screen != Screen::Play || previous != Screen::Play ||
         !m_level->player().m_health )
    {
      input = { .m_yaw = m_level->yaw(),
                .m_pitch = input.m_pitch,
                .m_view = input.m_view };
      m_controls.align( input.m_yaw );
    }
    const bool recenter =
        input.m_freeTurn && input.m_focus && !m_level->focused();
    m_level->update( dt, input, aspect );
    if ( recenter && !m_level->focused() )
      m_controls.align( -m_level->heading() );
    if ( m_level->focused() )
      m_controls.align( m_level->yaw() );
    const auto& player = m_level->player();
    m_audio->play( m_level->feedback(),
                   player.m_motorRunning && player.m_health > 0 );
    if ( !player.m_health )
    {
      m_screen = Screen::Defeat;
      if ( m_deathTime == 0 )
      {
        m_lost = { .m_position = m_level->position(), .m_gore = player.m_gore };
        m_audio->defeat();
      }
      m_deathTime += static_cast< float >( dt );
    }
  }

  auto ChainGore::update( EngineToolsInterface& tools, double dt,
                          engine::game::EventReaderInterface& events ) -> void
  {
    const auto viewport = tools.viewportDimensions();
    const bool loading = m_loadStage != LoadStage::Idle;
    if ( !m_level && !loading )
    {
      m_title->layout( viewport );
      if ( m_title->read( events ) )
      {
        m_usingPad = m_title->gamepad();
        m_controls.reset( m_usingPad, m_title->padState() );
        tools.requestFullscreen();
        tools.setMouseMode( m_usingPad ? MouseMode::Absolute
                                       : MouseMode::Relative );
        m_fadeTime = 0;
        m_loadStage = LoadStage::MenuFade;
      }
      return;
    }
    if ( loading )
      advanceLoading( tools, static_cast< float >( dt ) );
    const bool cameraActive = !loading && m_screen == Screen::Play;
    auto input = m_controls.read( events, dt, cameraActive,
                                  m_level ? -m_level->heading() : 0.F );
    if ( m_usingPad != input.m_freeTurn )
    {
      m_usingPad = input.m_freeTurn;
      tools.setMouseMode( m_usingPad ? MouseMode::Absolute
                                     : MouseMode::Relative );
    }
    if ( loading )
    {
      // Consume each tick's events, but never start an action under the title.
      m_controls.suspend();
      if ( !m_level )
        return;
      input = { .m_yaw = input.m_yaw,
                .m_pitch = input.m_pitch,
                .m_view = input.m_view };
    }
    if ( m_screen == Screen::Defeat && m_deathTime >= 1.25F )
    {
      m_deathTime += static_cast< float >( dt );
      if ( input.m_anyPress && m_deathTime >= retryDelaySeconds )
      {
        m_level.reset();
        m_controls.reset( m_usingPad, {} );
        m_title->layout( viewport );
        m_loadStage = LoadStage::Sound;
        return;
      }
    }
    else
      play( dt, input, viewport.y > 0 ? viewport.x / viewport.y : 16.F / 9.F );
    m_hud->layout( viewport, m_screen, m_usingPad, *m_level, m_level->souls(),
                   static_cast< float >( dt ), m_deathTime );
  }

  auto ChainGore::draw( const EngineToolsInterface&,
                        engine::game::DrawInterface& renderer ) const -> void
  {
    if ( !m_level )
    {
      const bool menu =
          m_loadStage == LoadStage::Idle || m_loadStage == LoadStage::MenuFade;
      m_title->draw( renderer, !menu );
      return;
    }
    renderer.setCollisionDebugRange( m_level->position(), 12.F );
    if ( m_screen != Screen::Map )
      m_level->draw( renderer );
    if ( m_screen == Screen::Play || m_screen == Screen::Map )
      m_hud->drawMap( renderer, *m_level );
    m_hud->draw( renderer );
    if ( m_loadStage == LoadStage::SceneFade )
      m_title->draw( renderer, true );
  }

  auto ChainGore::terminate() -> void
  {
    if ( m_audio )
      m_audio->stop();
    m_audio.reset();
    m_level.reset();
    m_hud.reset();
    m_title.reset();
  }
}  // namespace chaingore
