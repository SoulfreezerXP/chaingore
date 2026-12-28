#pragma once

#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <span>

#include "engine/game/asset_id.h"
#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  // A read-only view over the live simulation until the next tick.
  class ParticleBatch : public Entity
  {
  public:
    struct Instance
    {
      std::uint64_t m_serial;
      glm::vec3 m_position;
      glm::vec2 m_size;
      float m_angle;
      glm::vec4 m_color;
      AssetId m_textureId;
    };
    auto setInstances( std::span< const Instance > instances ) -> void;
    [[nodiscard]] auto instances() const -> std::span< const Instance >;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::span< const Instance > m_instances;
  };
}  // namespace engine::game
