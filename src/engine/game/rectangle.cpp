#include "engine/game/rectangle.h"

#include "engine/game/draw_interface.h"

namespace engine::game
{
  auto Rectangle::draw( DrawInterface& renderer ) const -> void
  {
    renderer.pushRectangle( *this );
  }
}  // namespace engine::game
