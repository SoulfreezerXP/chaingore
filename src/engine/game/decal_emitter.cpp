#include "engine/game/decal_emitter.h"

#include <memory>

namespace engine::game
{
  auto DecalEmitter::oldState() const -> const DecalEmitter*
  {
    return m_oldState ? m_oldState.get() : this;
  }

  auto DecalEmitter::saveOldState() -> void
  {
    if ( !m_oldState )
      m_oldState = std::make_unique< DecalEmitter >();

    m_oldState->setPosition( position() );
    m_oldState->setRotation( rotation() );
    m_oldState->setDimensions( dimensions() );
  }

  auto DecalEmitter::update( double ) -> void
  {
    // TODO: Emit and age decals at fixed ticks, with bounded lifetime/storage.
  }

  auto DecalEmitter::draw( RenderSubmissionInterface& ) const -> void
  {
    // TODO: Submit owned live decals for batched rendering.
  }
}  // namespace engine::game
