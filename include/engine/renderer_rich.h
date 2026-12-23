#pragma once

#include <glm/ext/matrix_float4x4.hpp>

#include "engine/camera.h"
#include "engine/renderer_basic.h"

namespace engine
{
  // Same rendering backend as Basic; only the presentation pose differs.
  class RendererRich final : public RendererBasic
  {
  public:
    auto render( double alpha ) -> void override;

  protected:
    [[nodiscard]] auto entityTransform( const Entity& entity ) const -> glm::mat4 override;
    [[nodiscard]] auto cameraView( const Camera& camera ) const -> glm::mat4 override;
    [[nodiscard]] auto poseVariesWithinTick( const Entity& entity ) const -> bool override;

  private:
    float m_alpha{ 1.0F };
  };
}  // namespace engine
