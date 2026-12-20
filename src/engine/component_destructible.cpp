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
    // TODO: Identify and detach hit components; keep visible geometry and
    // collision shapes consistent while unaffected components survive.
    return false;
  }
}  // namespace engine
