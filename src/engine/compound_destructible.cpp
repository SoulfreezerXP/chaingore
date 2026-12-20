#include "engine/compound_destructible.h"

#include <algorithm>
#include <vector>

#include "engine/destructible.h"
#include "engine/model_entity.h"

namespace engine
{
  auto CompoundDestructible::destructionType() const -> DestructionType
  {
    return DestructionType::Compound;
  }

  auto CompoundDestructible::addPart( ModelEntity& part ) -> void
  {
    if ( !m_destroyed && &part != this &&
         std::ranges::find( m_parts, &part ) == m_parts.end() )
    {
      m_parts.push_back( &part );
      part.setVisible( false );
    }
  }

  auto CompoundDestructible::parts() const
      -> const std::vector< ModelEntity* >&
  {
    return m_parts;
  }

  auto CompoundDestructible::destroy( const CollisionShape& ) -> bool
  {
    if ( m_destroyed || !isVisible() || m_parts.empty() )
    {
      return false;
    }

    // TODO: Activate replacement parts' collision and physical behavior along
    // with visibility; their lifetime must remain explicit.
    m_destroyed = true;
    setVisible( false );

    for ( auto* part : m_parts )
    {
      part->setVisible( true );
    }

    return true;
  }
}  // namespace engine
