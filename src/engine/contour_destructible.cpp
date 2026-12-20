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
    // TODO: Cut the affected contour and rebuild matching geometry/collision.
    // Preserve the unaffected portion instead of destroying the entire object.
    return false;
  }
}  // namespace engine
