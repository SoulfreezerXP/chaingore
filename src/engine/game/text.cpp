#include "engine/game/text.h"

#include <string>
#include <utility>

#include "engine/game/draw_interface.h"

namespace engine::game
{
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

  auto Text::draw( DrawInterface& renderer ) const -> void
  {
    renderer.pushText( *this );
  }
}  // namespace engine::game
