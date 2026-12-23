#include "engine/game/rectangle.h"

#include <glm/ext/vector_float4.hpp>
#include <memory>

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

  auto Rectangle::oldState() const -> const Rectangle*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto Rectangle::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< Rectangle >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
    m_oldState->m_color = m_color;
  }

  auto Rectangle::update( double ) -> void
  {
  }

  auto Rectangle::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushRectangle( this );
  }
}  // namespace engine::game
