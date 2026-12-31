#pragma once

#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <optional>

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
    // Perspective models are fully obscured by haze beyond this distance.
    static constexpr float visibilityDistance = 65.F;

    explicit Camera( TransformState transform = {},
                     Projection projection = Projection::Orthographic,
                     float zoom = 1.F );

    [[nodiscard]] auto viewProjection( const TransformState& pose,
                                       float aspect ) const -> glm::mat4;

    // Normalized screen position (top left is zero), or outside the view.
    [[nodiscard]] auto project( const TransformState& pose, glm::vec3 point,
                                float aspect ) const
        -> std::optional< glm::vec2 >;

  protected:
    auto draw( SceneRenderer& renderer, const RenderStates& states ) const
        -> void override;

  private:
    const glm::mat4 m_squareProjection;
  };
}  // namespace engine::game_ext
