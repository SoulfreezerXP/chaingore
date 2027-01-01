#pragma once

#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <optional>

#include "engine/game/entity.h"
#include "engine/game/entity_state.h"

namespace engine::game
{
  enum class Projection : std::uint8_t
  {
    Orthographic,
    Perspective,
    Telephoto
  };

  // An additional view can be drawn without adding a simulation entity.
  class CameraView
  {
  public:
    [[nodiscard]] static auto orthographic( glm::vec3 eye, glm::vec3 target,
                                            glm::vec3 up, float height )
        -> CameraView;
    [[nodiscard]] auto projectionMatrix( float aspect ) const -> glm::mat4;
    [[nodiscard]] auto viewMatrix() const -> const glm::mat4&
    {
      return m_view;
    }
    [[nodiscard]] auto position() const -> glm::vec3
    {
      return m_eye;
    }

  private:
    glm::vec3 m_eye{};
    glm::mat4 m_view{ 1.F };
    glm::mat4 m_projection{ 1.F };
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
    auto draw( DrawInterface& renderer, const RenderStates& states ) const
        -> void override;

  private:
    const glm::mat4 m_squareProjection;
  };
}  // namespace engine::game
