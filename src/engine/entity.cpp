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

  auto Entity::update( double ) -> void
  {
  }

  auto Entity::draw( Renderer& ) const -> void
  {
  }
}  // namespace engine
