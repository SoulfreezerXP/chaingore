#include "chaingore.h"

#include <memory>

#include "effects.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/event.h"
#include "engine/game/game_interface.h"
#include "engine/game/render_submission_interface.h"
#include "hud.h"
#include "level_demo.h"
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
    m_title = std::make_unique< StartScreen >( tools.assetManager() );
  }

  auto ChainGore::start( EngineToolsInterface& tools ) -> void
  {
    m_loading = false;
    if ( !m_hud )
      m_hud = std::make_unique< Hud >( tools.assetManager() );
    if ( !m_audio )
      m_audio = std::make_unique< Soundscape >( tools.assetManager(),
                                                tools.soundEngine() );
    m_audio->start();
    m_demo = std::make_unique< DemoLevel >( tools.assetManager(), m_lost );
    m_effects = std::make_unique< Effects >( tools.assetManager() );
    m_screen = Screen::Play;
    m_deathTime = 0;
  }

  auto ChainGore::play( double dt, PlayerInput input, float aspect ) -> void
  {
    const auto previous = m_screen;
    if ( m_demo->player().m_health )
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
         !m_demo->player().m_health )
    {
      input = { .m_yaw = m_demo->yaw(),
                .m_pitch = input.m_pitch,
                .m_view = input.m_view };
      m_controls.align( input.m_yaw );
    }
    const bool recenter =
        input.m_freeTurn && input.m_focus && !m_demo->focused();
    m_demo->update( dt, input, aspect );
    if ( recenter && !m_demo->focused() )
      m_controls.align( -m_demo->heading() );
    if ( m_demo->focused() )
      m_controls.align( m_demo->yaw() );
    const auto& player = m_demo->player();
    m_audio->play( m_demo->feedback(),
                   player.m_motorRunning && player.m_health > 0 );
    m_effects->update( *m_demo, static_cast< float >( dt ) );
    if ( !player.m_health )
    {
      m_screen = Screen::Play;
      if ( m_deathTime == 0 )
      {
        m_lost = { .m_position = m_demo->position(), .m_gore = player.m_gore };
        m_audio->defeat();
      }
      m_deathTime += static_cast< float >( dt );
      if ( m_deathTime >= 1.25F )
        m_screen = Screen::Defeat;
    }
  }

  auto ChainGore::update( EngineToolsInterface& tools, double dt,
                          engine::game::EventReaderInterface& events ) -> void
  {
    const auto viewport = tools.viewportDimensions();
    // Only the screen that received the events may turn the camera.
    const bool cameraActive =
        m_demo && m_screen == Screen::Play && m_demo->player().m_health > 0;
    if ( !m_demo )
    {
      m_title->layout( viewport );
      if ( !m_loading )
      {
        if ( m_title->read( events ) )
        {
          m_usingPad = m_title->gamepad();
          m_controls.reset( m_usingPad, m_title->padState() );
          tools.setMouseMode( m_usingPad ? MouseMode::Absolute
                                         : MouseMode::Relative );
          m_loading = true;
        }
        return;
      }
      start( tools );
    }
    const auto input =
        m_controls.read( events, dt, cameraActive, -m_demo->heading() );
    if ( m_usingPad != input.m_freeTurn )
    {
      m_usingPad = input.m_freeTurn;
      tools.setMouseMode( m_usingPad ? MouseMode::Absolute
                                     : MouseMode::Relative );
    }
    if ( m_screen == Screen::Defeat )
    {
      m_deathTime += static_cast< float >( dt );
      if ( input.m_anyPress && m_deathTime >= 2.25F )
      {
        m_effects.reset();
        m_demo.reset();
        m_controls.reset( m_usingPad, {} );
        m_loading = true;
        return;
      }
    }
    else
      play( dt, input, viewport.y > 0 ? viewport.x / viewport.y : 16.F / 9.F );
    m_hud->layout( viewport, m_screen, m_usingPad, *m_demo, m_effects->souls(),
                   static_cast< float >( dt ) );
  }

  auto ChainGore::draw(
      const EngineToolsInterface&,
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    if ( !m_demo )
    {
      m_title->draw( renderer, m_loading );
      return;
    }
    renderer.setCollisionDebugRange( m_demo->position(), 12.F );
    if ( m_screen != Screen::Map )
    {
      m_demo->draw( renderer );
      m_effects->draw( renderer );
    }
    if ( m_screen == Screen::Play || m_screen == Screen::Map )
      m_hud->drawMap( renderer, *m_demo );
    m_hud->draw( renderer );
  }

  auto ChainGore::terminate() -> void
  {
    if ( m_audio )
      m_audio->stop();
    m_audio.reset();
    m_effects.reset();
    m_demo.reset();
    m_hud.reset();
    m_title.reset();
  }
}  // namespace chaingore
