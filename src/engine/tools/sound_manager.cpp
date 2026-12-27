#include "sound_manager.h"

#include <filesystem>
#include <string_view>

#include "../platform/platform.h"
#include "asset_manager.h"

namespace engine::tools
{
  SoundManager::SoundManager( const AssetManager& assetManager )
      : m_assetManager{ assetManager }
  {
  }

  auto SoundManager::preload( std::string_view name ) -> void
  {
    platform::Platform::preloadSound( m_assetManager.soundPath( name ).string() );
  }

  auto SoundManager::play( std::string_view name ) -> void
  {
    platform::Platform::playSound( m_assetManager.soundPath( name ).string() );
  }

  auto SoundManager::startLoop( std::string_view name ) -> void
  {
    platform::Platform::startSoundLoop(
        m_assetManager.soundPath( name ).string() );
  }

  auto SoundManager::stopLoop( std::string_view name ) -> void
  {
    platform::Platform::stopSoundLoop(
        m_assetManager.soundPath( name ).string() );
  }

  auto SoundManager::playMusic( std::string_view name ) -> void
  {
    platform::Platform::playMusic( m_assetManager.soundPath( name ).string() );
  }
}  // namespace engine::tools
