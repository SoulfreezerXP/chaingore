#include "engine/game/box.h"

#include <glm/ext/vector_float3.hpp>

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto Box::color() const -> glm::vec3
  {
    return m_color;
  }

  auto Box::setColor( glm::vec3 color ) -> void
  {
    m_color = color;
  }

  auto Box::update( double ) -> void
  {
  }

  auto Box::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushBox( this );
  }
}  // namespace engine::game
