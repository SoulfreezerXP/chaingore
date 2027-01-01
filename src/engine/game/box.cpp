#include "engine/game/box.h"

#include <glm/ext/vector_float3.hpp>
#include <utility>

#include "engine/game/draw_interface.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/render_state.h"

namespace engine::game
{
  Box::Box( EntityState initial, glm::vec3 color )
      : Entity{ std::move( initial ) }, m_color{ color }
  {
  }

  auto Box::draw( DrawInterface& renderer, const RenderStates& states ) const
      -> void
  {
    renderer.pushBox( m_color, states );
    renderer.pushDebug( states.m_current, nullptr );
  }
}  // namespace engine::game
