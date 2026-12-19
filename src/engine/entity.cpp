#include "engine/entity.h"

namespace engine
{
  Entity::~Entity() = default;

  auto Entity::attach( Entity& ) -> void
  {
  }

  auto Entity::detach( Entity& ) -> void
  {
  }
}  // namespace engine
