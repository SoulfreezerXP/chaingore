#pragma once

#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>

#include "engine/game/box.h"
#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  enum class Projection : std::uint8_t
  {
    Orthographic,
    Perspective,
    Telephoto
  };

  class Camera : public Entity
  {
  public:
    Camera();

    auto setProjection( Projection projection ) -> void;

    // Absolute magnification relative to the selected projection's default.
    auto zoom( float factor ) -> void;

    // Immediately position the camera at target.position() + offset and
    // look at the target. Its rotation does not affect the camera.
    // The target must remain alive until stopFollowing() or camera destruction.
    auto follow( const Entity& target, glm::vec3 offset ) -> void;
    auto stopFollowing() -> void;

    // Right-handed view, +Z forward; rotation is yaw, pitch, roll (Y, X, Z).
    [[nodiscard]] auto viewMatrix() const -> glm::mat4;
    [[nodiscard]] auto projectionMatrix( float aspectRatio ) const -> glm::mat4;

    // Screen direction at the view center to ground direction (world X, -Z).
    [[nodiscard]] auto screenToGroundDirection( glm::vec2 direction ) const
        -> glm::vec2;

    [[nodiscard]] auto oldState() const -> const Camera* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    auto updateDebugBox() -> void;

    std::unique_ptr< Camera > m_oldState;
    // Set only on the old-state object; preserve the actual optical view.
    std::optional< glm::mat4 > m_snapshotView;
    Box m_debugBox;
    Projection m_projection{ Projection::Orthographic };
    float m_zoom{ 1.0F };

    const Entity* m_followTarget{};
    glm::vec3 m_followOffset{ 0.0F };
  };
}  // namespace engine::game
