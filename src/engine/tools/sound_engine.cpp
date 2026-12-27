#include "sound_engine.h"

#include "../platform/platform.h"
#include "engine/game/asset_id.h"
#include "engine/game/asset_reader_interface.h"

namespace engine::tools
{
  SoundEngine::SoundEngine( const game::AssetReaderInterface& assetReader )
      : m_assetReader{ assetReader }
  {
  }

  auto SoundEngine::preload( game::AssetId soundId ) -> void
  {
    platform::Platform::preloadSound( m_assetReader.sound( soundId ) );
  }

  auto SoundEngine::play( game::AssetId soundId ) -> void
  {
    platform::Platform::playSound( m_assetReader.sound( soundId ) );
  }

  auto SoundEngine::startLoop( game::AssetId soundId ) -> void
  {
    platform::Platform::startSoundLoop( m_assetReader.sound( soundId ) );
  }

  auto SoundEngine::stopLoop( game::AssetId soundId ) -> void
  {
    platform::Platform::stopSoundLoop( soundId );
  }

  auto SoundEngine::playMusic( game::AssetId soundId ) -> void
  {
    platform::Platform::playMusic( m_assetReader.sound( soundId ) );
  }

  auto SoundEngine::setPaused( bool paused ) -> void
  {
    platform::Platform::pauseSounds( paused );
  }

  auto SoundEngine::releaseSound( game::AssetId soundId ) -> void
  {
    platform::Platform::releaseSound( soundId );
  }
}  // namespace engine::tools
