#pragma once

#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"

namespace engine::game_ext
{
  enum class Projection : std::uint8_t
  {
    Orthographic,
    Perspective,
    Telephoto
  };

  // Local +Z points forward, +Y points up. The viewport determines the aspect
  // ratio.
  class Camera : public Entity
  {
  public:
    explicit Camera( TransformState transform = {},
                     Projection projection = Projection::Orthographic,
                     float zoom = 1.F );

  protected:
    auto draw( SceneRenderer& renderer, const RenderStates& states ) const
        -> void override;

  private:
    const glm::mat4 m_squareProjection;
  };
}  // namespace engine::game_ext
