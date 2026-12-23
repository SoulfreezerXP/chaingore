#pragma once

#include <glm/ext/matrix_float4x4.hpp>

#include "engine/game/camera.h"
#include "renderer/renderer_basic.h"

namespace renderer
{
  // Same rendering backend as Basic; only the presentation pose differs.
  class RendererRich final : public RendererBasic
  {
  public:
    auto render( double alpha ) -> void override;

  protected:
    [[nodiscard]] auto entityTransform( const engine::game::Entity& entity ) const -> glm::mat4 override;
    [[nodiscard]] auto cameraView( const engine::game::Camera& camera ) const -> glm::mat4 override;
    [[nodiscard]] auto poseVariesWithinTick( const engine::game::Entity& entity ) const -> bool override;

  private:
    float m_alpha{ 1.0F };
  };
}  // namespace renderer
