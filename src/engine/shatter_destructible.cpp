#include "engine/shatter_destructible.h"

#include "engine/destructible.h"

namespace engine
{
  auto ShatterDestructible::destructionType() const -> DestructionType
  {
    return DestructionType::Shatter;
  }

  auto ShatterDestructible::destroy( const CollisionShape& ) -> bool
  {
    if ( m_destroyed || !isVisible() )
    {
      return false;
    }

    // TODO: Spawn fragments with matching collision and physical motion;
    // hiding the original is only the initial destruction state.
    m_destroyed = true;
    setVisible( false );
    return true;
  }
}  // namespace engine
