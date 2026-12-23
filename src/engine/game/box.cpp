#include "engine/game/box.h"

#include <glm/ext/vector_float3.hpp>
#include <memory>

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

  auto Box::oldState() const -> const Box*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto Box::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< Box >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
    m_oldState->m_color = m_color;
  }

  auto Box::update( double ) -> void
  {
  }

  auto Box::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushBox( this );
  }
}  // namespace engine::game
