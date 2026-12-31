#include "soundscape.h"

#include <array>

#include "combat.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/sound_engine_interface.h"

namespace chaingore
{
  Soundscape::Soundscape( engine::game::AssetManagerInterface& assets,
                          engine::game::SoundEngineInterface& output )
      : m_output{ output }
  {
    const auto load = [ & ]( const char* name ) -> Clip
    {
      const auto sound = assets.loadSound( name );
      output.preload( sound->id() );
      return sound;
    };
    m_ravens = load( "ravens" );
    m_engine = load( "chainsaw-idle-loop" );
    m_music = assets.loadSound( "d-trance" );
    m_contact = load( "chainsaw-swing" );
    m_swing = load( "chainsaw-swing-accent" );
    m_impact = load( "chainsaw-stone-impact" );
    m_wood = load( "chainsaw-contact-wall" );
    m_crash = load( "wall-break" );
    m_glass = load( "glass-break" );
    m_pickup = load( "item-pickup" );
    m_bones = load( "gore-bones" );
    m_hit = load( "gore-contact" );
    m_splatter = load( "gore-splatter" );
    m_block = load( "guard-impact" );
    m_open = load( "pack-open" );
    m_close = load( "pack-close" );
    m_defeat = load( "defeat" );
  }
  auto Soundscape::start() -> void
  {
    m_output.playMusic( m_music->id(), 10.F );
  }

  auto Soundscape::play( const Feedback& feedback, bool running ) -> void
  {
    if ( running && !m_running )
    {
      m_output.startLoop( m_engine->id() );
      m_running = true;
    }
    else if ( !running )
      stop();
    // A single stroke can contact multiple facade pieces in one tick.
    std::array< bool, static_cast< unsigned >( Effect::Count ) > heard{};

    for ( const auto& cue : feedback )
    {
      auto& played = heard.at( static_cast< unsigned >( cue.m_effect ) );
      if ( played )
        continue;
      played = true;
      switch ( cue.m_effect )
      {
        case Effect::Ravens:
          m_output.play( m_ravens->id() );
          break;
        case Effect::PickUp:
        case Effect::Recover:
          m_output.play( m_pickup->id() );
          break;
        case Effect::Swing:
          m_output.play( m_swing->id() );
          break;
        case Effect::Metal:
        case Effect::GroundImpact:
        case Effect::Impact:
          m_output.play( m_impact->id() );
          break;
        case Effect::Block:
          m_output.play( m_block->id() );
          break;
        case Effect::Wound:
          m_output.play( m_hit->id() );
          break;
        case Effect::Flesh:
        case Effect::Kill:
          m_output.play( m_contact->id() );
          m_output.play( m_hit->id() );
          m_output.play( m_bones->id() );
          m_output.play( m_splatter->id() );
          break;
        case Effect::Crash:
          m_output.play( m_crash->id() );
          break;
        case Effect::Wood:
          m_output.play( m_wood->id() );
          break;
        case Effect::Glass:
          m_output.play( m_glass->id() );
          break;
        case Effect::Splinter:
        case Effect::Count:
        case Effect::Leaves:
        case Effect::Rewarded:
          break;
      }
    }
  }

  auto Soundscape::stop() -> void
  {
    if ( m_running )
      m_output.stopLoop( m_engine->id() );
    m_running = false;
  }
  auto Soundscape::defeat() -> void
  {
    stop();
    m_output.stopMusic( .95F );
    m_output.play( m_defeat->id() );
  }
  auto Soundscape::inventory( bool opened ) -> void
  {
    m_output.play( ( opened ? m_open : m_close )->id() );
  }
}  // namespace chaingore
