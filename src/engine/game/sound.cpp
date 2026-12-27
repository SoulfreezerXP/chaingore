#include "engine/game/sound.h"

#include <span>
#include <stdexcept>
#include <utility>

#include "engine/game/asset_id.h"

namespace engine::game
{
  Sound::Sound( AssetId id, Data encodedBytes )
      : m_id{ id }, m_encodedBytes{ std::move( encodedBytes ) }
  {
    if ( m_encodedBytes.empty() )
      throw std::invalid_argument( "Empty sound data" );
  }

  auto Sound::id() const -> AssetId
  {
    return m_id;
  }

  auto Sound::encodedBytes() const -> std::span< const char >
  {
    return m_encodedBytes;
  }
}  // namespace engine::game
