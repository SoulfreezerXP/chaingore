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
    return false;
  }
}  // namespace engine
