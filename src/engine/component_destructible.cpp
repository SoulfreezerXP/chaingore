#include "engine/component_destructible.h"

#include "engine/destructible.h"

namespace engine
{
  auto ComponentDestructible::destructionType() const -> DestructionType
  {
    return DestructionType::Component;
  }

  auto ComponentDestructible::destroy( const CollisionShape& ) -> bool
  {
    return false;
  }
}  // namespace engine
