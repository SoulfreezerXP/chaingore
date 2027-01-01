#include "soundscape.h"

#include <optional>
#include <set>
#include <string>
#include <utility>

#include "combat.h"
#include "engine/game/asset_id.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/sound_engine_interface.h"
#include "game_level.h"
#include "level_definition.h"
#include "trigger_context.h"

namespace chaingore
{
  namespace
  {
    auto actionFor( Effect effect ) -> std::optional< SoundAction >
    {
      using enum SoundAction;
      switch ( effect )
      {
        case Effect::Ravens:
          return Ravens;
        case Effect::PickUp:
          return PickUp;
        case Effect::Recover:
          return Recover;
        case Effect::Swing:
          return Swing;
        case Effect::Metal:
          return Metal;
        case Effect::GroundImpact:
          return GroundImpact;
        case Effect::Impact:
          return Impact;
        case Effect::Block:
          return Block;
        case Effect::Wound:
        case Effect::Flesh:
          return Hit;
        case Effect::Kill:
          return Kill;
        case Effect::Crash:
          return Crash;
        case Effect::Wood:
          return Wood;
        case Effect::Glass:
          return Glass;
        case Effect::Splinter:
        case Effect::Count:
        case Effect::Leaves:
        case Effect::Rewarded:
          return {};
      }
      std::unreachable();
    }
  }  // namespace

  Soundscape::Soundscape( engine::game::AssetManagerInterface& assets,
                          engine::game::SoundEngineInterface& output,
                          const LevelDefinition& definition )
      : m_output{ output }
  {
    std::set< engine::game::AssetId > preloaded;
    const auto load = [ & ]( const std::string& name ) -> Clip
    {
      auto sound = assets.loadSound( name );
      if ( preloaded.insert( sound->id() ).second )
        output.preload( sound->id() );
      return sound;
    };
    const auto prepare = [ & ]( const SoundMapping& mapping,
                                Sounds& sounds ) -> void
    {
      for ( const auto& [ action, names ] : mapping )
      {
        auto& layers = sounds[ action ].m_layers;
        for ( const auto& name : names ) layers.push_back( load( name ) );
      }
    };
    const auto& audio = definition.m_audio;
    if ( !audio.m_music.empty() )
      m_music = assets.loadSound( audio.m_music );
    if ( !audio.m_sawIdle.empty() )
      m_engine = load( audio.m_sawIdle );
    prepare( audio.m_sounds, m_common );
    for ( const auto& object : definition.m_objects )
      if ( !object.m_sounds.empty() )
        prepare( object.m_sounds, m_overrides[ object.m_name ] );
  }

  auto Soundscape::bindActors( const GameLevel& level ) -> void
  {
    // Respawning gives the new actors new IDs. Reuse the preloaded clips.
    m_actors.clear();
    for ( auto& [ name, sounds ] : m_overrides )
      for ( const auto id : level.objectIds( name ) )
        m_actors.emplace( id, &sounds );
  }

  auto Soundscape::start() -> void
  {
    if ( m_music )
      m_output.playMusic( m_music->id(), 10.F );
  }

  auto Soundscape::playAction( SoundAction action, EntityId actor ) -> void
  {
    auto* sounds = &m_common;
    if ( const auto entry = m_actors.find( actor );
         entry != m_actors.end() && entry->second->contains( action ) )
      sounds = entry->second;
    const auto found = sounds->find( action );
    if ( found == sounds->end() )
      return;

    // A stroke can hit several panels. Suppress repeats of that mix only.
    auto& mix = found->second;
    if ( mix.m_lastTick == m_tick )
      return;
    mix.m_lastTick = m_tick;
    for ( const auto& clip : mix.m_layers ) m_output.play( clip->id() );
  }

  auto Soundscape::play( const Feedback& feedback, bool running ) -> void
  {
    if ( running && !m_running && m_engine )
    {
      m_output.startLoop( m_engine->id() );
      m_running = true;
    }
    else if ( !running )
      stop();
    ++m_tick;
    for ( const auto& cue : feedback )
      if ( const auto action = actionFor( cue.m_effect ) )
        playAction( *action, cue.m_actor );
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
    if ( m_music )
      m_output.stopMusic( .95F );
    ++m_tick;
    playAction( SoundAction::Defeat, {} );
  }

  auto Soundscape::inventory( bool opened ) -> void
  {
    ++m_tick;
    playAction(
        opened ? SoundAction::InventoryOpen : SoundAction::InventoryClose, {} );
  }
}  // namespace chaingore
