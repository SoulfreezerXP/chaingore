#include "engine/game/text.h"

#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <string>
#include <utility>

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto Text::color() const -> glm::vec4
  {
    return m_color;
  }

  auto Text::setColor( glm::vec4 color ) -> void
  {
    m_color = color;
  }

  auto Text::text() const -> const std::string&
  {
    return m_text;
  }

  auto Text::setText( std::string text ) -> void
  {
    m_text = std::move( text );
  }

  auto Text::height() const -> float
  {
    return m_height;
  }

  auto Text::setHeight( float height ) -> void
  {
    m_height = height;
  }

  auto Text::oldState() const -> const Text*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto Text::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< Text >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
    m_oldState->m_color = m_color;
    m_oldState->m_text = m_text;
    m_oldState->m_height = m_height;
  }

  auto Text::update( double ) -> void
  {
  }

  auto Text::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushText( this );
  }
}  // namespace engine::game
