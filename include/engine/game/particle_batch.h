#pragma once

#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <span>

#include "engine/game/asset_id.h"

namespace engine::game
{
  class DrawInterface;

  // A read-only view over the live simulation until the next tick.
  class ParticleBatch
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
    ParticleBatch();
    ParticleBatch( const ParticleBatch& ) = delete;
    auto operator=( const ParticleBatch& ) -> ParticleBatch& = delete;
    [[nodiscard]] auto id() const -> std::uint64_t
    {
      return m_id;
    }

    auto draw( DrawInterface& renderer ) const -> void;

  private:
    std::uint64_t m_id;
    std::span< const Instance > m_instances;
  };
}  // namespace engine::game
