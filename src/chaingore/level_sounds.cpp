#include "chaingore/level_sounds.h"

#include "engine/game/asset_manager_interface.h"
#include "engine/game/sound.h"
#include "engine/game/sound_engine_interface.h"

namespace chaingore
{
  LevelSounds::LevelSounds( engine::game::AssetManagerInterface& assetManager,
                            engine::game::SoundEngineInterface& soundEngine )
      : m_soundEngine{ soundEngine },
        m_music{ assetManager.loadSound( "abandoned_silences" ) },
        m_chainsawIdle{ assetManager.loadSound( "chainsaw-idle-loop" ) },
        m_chainsawSwing{ assetManager.loadSound( "chainsaw-swing-accent" ) },
        m_wallContact{ assetManager.loadSound( "chainsaw-contact-wall" ) },
        m_wallBreak{ assetManager.loadSound( "wall-break" ) }
  {
    m_soundEngine.preload( m_chainsawIdle->id() );
    m_soundEngine.preload( m_chainsawSwing->id() );
    m_soundEngine.preload( m_wallContact->id() );
    m_soundEngine.preload( m_wallBreak->id() );
  }

  auto LevelSounds::playMusic() const -> void
  {
    m_soundEngine.playMusic( m_music->id() );
  }

  auto LevelSounds::startChainsawIdle() const -> void
  {
    m_soundEngine.startLoop( m_chainsawIdle->id() );
  }

  auto LevelSounds::stopChainsawIdle() const -> void
  {
    m_soundEngine.stopLoop( m_chainsawIdle->id() );
  }

  auto LevelSounds::playChainsawSwing() const -> void
  {
    m_soundEngine.play( m_chainsawSwing->id() );
  }

  auto LevelSounds::playWallContact() const -> void
  {
    m_soundEngine.play( m_wallContact->id() );
  }

  auto LevelSounds::playWallBreak() const -> void
  {
    m_soundEngine.play( m_wallBreak->id() );
  }
}  // namespace chaingore
