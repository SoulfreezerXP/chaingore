#include "engine/game/rectangle.h"

#include <glm/ext/vector_float4.hpp>

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto Rectangle::color() const -> glm::vec4
  {
    return m_color;
  }

  auto Rectangle::setColor( glm::vec4 color ) -> void
  {
    m_color = color;
  }

  auto Rectangle::update( double ) -> void
  {
  }

  auto Rectangle::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushRectangle( this );
  }
}  // namespace engine::game
