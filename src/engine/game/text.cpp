#include "engine/game/text.h"

#include <glm/ext/vector_float4.hpp>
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

  auto Text::update( double ) -> void
  {
  }

  auto Text::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushText( this );
  }
}  // namespace engine::game
