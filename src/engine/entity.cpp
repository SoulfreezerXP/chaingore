#include "engine/entity.h"

namespace engine
{
  Entity::~Entity() = default;

  auto Entity::update( double ) -> void
  {
  }

  auto Entity::draw( Renderer& ) const -> void
  {
  }
}  // namespace engine
