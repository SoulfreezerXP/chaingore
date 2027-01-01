#include "engine/game/sprite.h"

#include <memory>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/draw_interface.h"
#include "engine/game/texture.h"

namespace engine::game
{
  auto Sprite::textureId() const -> AssetId
  {
    return m_texture ? m_texture->id() : AssetId::None;
  }

  auto Sprite::setTexture( std::shared_ptr< const Texture > texture ) -> void
  {
    m_texture = std::move( texture );
  }

  auto Sprite::draw( DrawInterface& renderer ) const -> void
  {
    renderer.pushSprite( *this );
  }
}  // namespace engine::game
