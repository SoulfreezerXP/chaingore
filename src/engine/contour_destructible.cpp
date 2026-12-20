#include "engine/contour_destructible.h"

#include "engine/destructible.h"

namespace engine
{
  auto ContourDestructible::destructionType() const -> DestructionType
  {
    return DestructionType::Contour;
  }
}  // namespace engine
