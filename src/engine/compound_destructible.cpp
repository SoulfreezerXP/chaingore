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
    if ( &part != this &&
         std::ranges::find( m_parts, &part ) == m_parts.end() )
    {
      m_parts.push_back( &part );
    }
  }

  auto CompoundDestructible::parts() const
      -> const std::vector< ModelEntity* >&
  {
    return m_parts;
  }
}  // namespace engine
