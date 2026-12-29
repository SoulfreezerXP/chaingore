#include "sound_engine.h"

#include <cmath>
#include <stdexcept>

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

  auto SoundEngine::playMusic( game::AssetId soundId, float fadeSeconds,
                               float startSeconds ) -> void
  {
    if ( !std::isfinite( fadeSeconds ) || fadeSeconds < 0.F )
      throw std::invalid_argument( "Invalid music fade duration" );
    if ( !std::isfinite( startSeconds ) || startSeconds < 0.F )
      throw std::invalid_argument( "Invalid music start offset" );
    platform::Platform::playMusic( m_assetReader.sound( soundId ), fadeSeconds,
                                   startSeconds );
  }

  auto SoundEngine::stopMusic( float fadeSeconds ) -> void
  {
    if ( !std::isfinite( fadeSeconds ) || fadeSeconds < 0.F )
      throw std::invalid_argument( "Invalid music fade duration" );
    platform::Platform::stopMusic( fadeSeconds );
  }

  auto SoundEngine::duckMusic( float gain, float recoverySeconds,
                               float holdSeconds ) -> void
  {
    if ( !( gain >= 0.F && gain <= 1.F ) || !std::isfinite( recoverySeconds ) ||
         recoverySeconds <= 0.F || !std::isfinite( holdSeconds ) ||
         holdSeconds < 0.F )
      throw std::invalid_argument( "Invalid music ducking envelope" );
    platform::Platform::duckMusic( gain, recoverySeconds, holdSeconds );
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
