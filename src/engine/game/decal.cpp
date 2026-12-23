#include "engine/game/decal.h"

#include <memory>

#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  auto Decal::oldState() const -> const Decal*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto Decal::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< Decal >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
  }

  auto Decal::update( double ) -> void
  {
    // TODO: Maintain decal lifetime/attachment where needed; projection and
    // blending belong to the renderer.
  }

  auto Decal::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushDecal( this );
  }
}  // namespace engine::game
