#include "engine/game/sprite.h"

#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <utility>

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

  auto Sprite::texture() const -> const Texture*
  {
    return m_texture.get();
  }

  auto Sprite::setTexture( std::shared_ptr< const Texture > texture ) -> void
  {
    m_texture = std::move( texture );
  }

  auto Sprite::oldState() const -> const Sprite*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto Sprite::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< Sprite >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
    m_oldState->m_color = m_color;
    m_oldState->m_texture = m_texture;
  }

  auto Sprite::update( double ) -> void
  {
  }

  auto Sprite::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushSprite( this );
  }
}  // namespace engine::game
