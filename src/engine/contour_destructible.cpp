#include "engine/contour_destructible.h"

#include "engine/destructible.h"

namespace engine
{
  auto ContourDestructible::destructionType() const -> DestructionType
  {
    return DestructionType::Contour;
  }

  auto ContourDestructible::destroy( const CollisionShape& ) -> bool
  {
    return false;
  }
}  // namespace engine
