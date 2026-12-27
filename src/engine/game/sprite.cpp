#include "engine/game/sprite.h"

#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game/texture.h"

namespace engine::game
{
  auto Sprite::color() const -> glm::vec4
  {
    return m_color;
  }

  auto Sprite::setColor( glm::vec4 color ) -> void
  {
    m_color = color;
  }

  auto Sprite::textureId() const -> AssetId
  {
    return m_texture ? m_texture->id() : AssetId::None;
  }

  auto Sprite::setTexture( std::shared_ptr< const Texture > texture ) -> void
  {
    m_texture = std::move( texture );
  }

  auto Sprite::update( double ) -> void
  {
  }

  auto Sprite::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushSprite( this );
  }
}  // namespace engine::game
