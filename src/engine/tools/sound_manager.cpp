#include "sound_manager.h"

#include <filesystem>
#include <string_view>

#include "../platform/platform.h"
#include "asset_loader.h"

namespace engine::tools
{
  SoundManager::SoundManager( const AssetLoader& loader ) : m_loader{ loader }
  {
  }

  auto SoundManager::preload( std::string_view id ) -> void
  {
    platform::Platform::preloadSound( m_loader.soundPath( id ).string() );
  }

  auto SoundManager::play( std::string_view id ) -> void
  {
    platform::Platform::playSound( m_loader.soundPath( id ).string() );
  }

  auto SoundManager::startLoop( std::string_view id ) -> void
  {
    platform::Platform::startSoundLoop( m_loader.soundPath( id ).string() );
  }

  auto SoundManager::stopLoop( std::string_view id ) -> void
  {
    platform::Platform::stopSoundLoop( m_loader.soundPath( id ).string() );
  }

  auto SoundManager::playMusic( std::string_view id ) -> void
  {
    platform::Platform::playMusic( m_loader.soundPath( id ).string() );
  }
}  // namespace engine::tools
