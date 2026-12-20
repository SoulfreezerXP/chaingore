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

    m_destroyed = true;
    setVisible( false );
    return true;
  }
}  // namespace engine
