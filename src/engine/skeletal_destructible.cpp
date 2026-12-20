#include "engine/skeletal_destructible.h"

#include "engine/destructible.h"

namespace engine
{
  auto SkeletalDestructible::destructionType() const -> DestructionType
  {
    return DestructionType::Skeletal;
  }

  auto SkeletalDestructible::destroy( const CollisionShape& ) -> bool
  {
    // TODO: Resolve the hit to skeletal parts, detach affected geometry and
    // collision, and preserve the surviving skeleton's animation.
    return false;
  }
}  // namespace engine
